#!/usr/bin/env python3
"""Makes the sounds of Minkowski Kart that are not recordings.

All sounds are computed here from sines and noise. The only exceptions are the
engines of the karts: they are changed copies of engine_small.ogg and
engine_large.ogg, so the licence and the authors of those two files stay valid
for them, see stk-assets/sfx/licenses.txt.

Needs numpy, and ffmpeg with libvorbis. Every sound has its own fixed seed, so
that a sound doesn't change if another one is added or edited.

    python tools/generate_sfx.py                      writes all sounds
    python tools/generate_sfx.py photon_fire dark     writes only these sounds
    python tools/generate_sfx.py --out DIR            writes to another folder
    python tools/generate_sfx.py --list               shows names and targets
"""

import argparse
import os
import re
import subprocess
import sys
import zlib

import numpy as np

RATE = 44100
TAU = 2.0 * np.pi
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SFX = "stk-assets/sfx"

# The highest allowed true peak of a finished file in dBTP
MAX_PEAK = -1.0

SOUNDS = {}


def sound(target, folder=SFX, loop=False, quality=5):
    """Registers a sound.
     target: Loudness in LUFS, of the loudest 0.4 s, or of all of a loop.
     loop:   The end has to fit to the start.
     quality: Of the ogg file. A loop with little noise needs a high one, because
             errors of the codec at its ends could be heard as a soft click.
    """
    def add(function):
        SOUNDS[function.__name__] = (function, target, folder, loop, quality)
        return function
    return add


# ----------------------------------------------------------------------------
# Building blocks. 'loop' means that a filter or an echo continues at the start
# of the sound when it reaches the end, so that the sound can be repeated.
# ----------------------------------------------------------------------------
def times(seconds):
    return np.arange(int(round(seconds * RATE))) / RATE


def envelope(t, *points):
    """Straight lines between (time, value) points, with the corners rounded."""
    x, y = zip(*points)
    e = np.interp(t, x, y)
    n = 2 * int(0.002 * RATE) + 1
    window = np.hanning(n + 2)[1:-1]
    padded = np.pad(e, n // 2, mode="edge")
    return np.convolve(padded, window / window.sum(), "valid")


def sweep(t, *points):
    """Frequencies between (time, frequency) points, even for the ear."""
    x, y = zip(*points)
    return np.exp(np.interp(t, x, np.log(y)))


def sine(frequency, phase=0.0):
    """A sine wave whose frequency changes with time."""
    return np.sin(TAU * np.cumsum(frequency) / RATE + phase)


def tone(t, frequency, phase=0.0):
    return np.sin(TAU * frequency * t + phase)


def decay(t, start, seconds):
    """Falls to 1/e in the given time, silent before the start."""
    after = np.maximum(t - start, 0.0)
    return np.where(t >= start, np.exp(-after / seconds), 0.0) * \
        np.clip(after / 0.0015, 0.0, 1.0)


def shape(x, gain):
    """Filters with a gain for each frequency. This is always a loop."""
    f = np.fft.rfftfreq(len(x), 1.0 / RATE)
    return np.fft.irfft(np.fft.rfft(x) * gain(f), len(x))


def low(f, cut, order=2):
    return 1.0 / np.sqrt(1.0 + (f / cut) ** (2 * order))


def high(f, cut, order=2):
    r = (f / cut) ** order
    return r / np.sqrt(1.0 + r * r)


def bell(f, centre, octaves):
    """A band around a centre, whose width is given in octaves."""
    return np.exp(-0.5 * (np.log2(np.maximum(f, 1.0) / centre) / octaves) ** 2)


def level(x, rms=1.0):
    return x * (rms / (np.sqrt(np.mean(x * x)) + 1e-12))


def pink(rng, n):
    """Noise that has the same power in each octave."""
    return level(shape(rng.standard_normal(n),
                       lambda f: 1.0 / np.sqrt(np.maximum(f, 20.0))))


def moving(x, gain, loop=False, size=2048):
    """A filter that changes with time: gain(t, f) for arrays of both."""
    hop = size // 4
    n = len(x)
    padded = np.pad(x, size, mode="wrap" if loop else "constant")
    window = np.sin(np.pi * (np.arange(size) + 0.5) / size)
    starts = np.arange(0, len(padded) - size + 1, hop)
    f = np.fft.rfftfreq(size, 1.0 / RATE)[None, :]
    t = ((starts - size // 2) / RATE)[:, None]
    if loop:
        t = t % (n / RATE)
    out = np.zeros(len(padded))
    norm = np.zeros(len(padded))
    frames = np.stack([padded[s:s + size] for s in starts]) * window
    frames = np.fft.irfft(np.fft.rfft(frames, axis=1) * gain(t, f), size,
                          axis=1) * window
    for s, frame in zip(starts, frames):
        out[s:s + size] += frame
        norm[s:s + size] += window * window
    return (out / np.maximum(norm, 1e-6))[size:size + n]


def room(rng, x, seconds, amount, cut=5000.0, loop=False):
    """Adds an echo that gets darker while it fades out."""
    t = times(seconds * 1.6)
    ir = rng.standard_normal(len(t)) * np.exp(-6.9 * t / seconds)
    ir = moving(ir, lambda t, f: high(f, 120.0, 1) * low(
        f, 200.0 + cut * np.exp(-3.0 * np.maximum(t, 0.0) / seconds), 1))
    ir[:int(0.012 * RATE)] = 0.0
    ir /= np.sqrt(np.sum(ir * ir))
    n = len(x)
    if loop:
        wrapped = np.zeros(n)
        for s in range(0, len(ir), n):
            part = ir[s:s + n]
            wrapped[:len(part)] += part
        wet = np.fft.irfft(np.fft.rfft(x) * np.fft.rfft(wrapped), n)
    else:
        m = n + len(ir)
        wet = np.fft.irfft(np.fft.rfft(x, m) * np.fft.rfft(ir, m), m)[:n]
    return x + amount * wet


def grains(rng, n, starts, make, loop=False):
    """Puts many short sounds on top of each other."""
    out = np.zeros(n)
    for s in starts:
        g = make(rng)
        index = int(s * RATE) + np.arange(len(g))
        if loop:
            np.add.at(out, index % n, g)
        else:
            inside = index < n
            out[index[inside]] += g[inside]
    return out


def wander(rng, n, rate):
    """A slow random curve with a mean of 0 and a deviation of 1. A loop."""
    return level(shape(rng.standard_normal(n), lambda f: (f > 0) * low(f, rate, 3)))


def soft_clip(x, drive):
    return np.tanh(x * drive) / np.tanh(drive)


def fade(x, start, end):
    """Fades both ends of a sound, so that it can't click."""
    n = len(x)
    a, b = int(start * RATE), int(end * RATE)
    x = x.copy()
    if a:
        x[:a] *= 0.5 - 0.5 * np.cos(np.pi * np.arange(a) / a)
    if b:
        x[n - b:] *= 0.5 + 0.5 * np.cos(np.pi * (np.arange(b) + 1) / b)
    return x


def limit(x, ceiling, loop=False):
    """Lowers only the moments around a peak, with a smooth gain."""
    n = len(x)
    pad = 4096
    padded = np.pad(x, pad, mode="wrap" if loop else "constant")
    # Peaks between the samples also count
    m = len(padded) // 2 * 2
    spectrum = np.fft.rfft(padded[:m])
    spectrum[-1] *= 0.5
    peak = np.abs(np.fft.irfft(spectrum, 4 * m) * 4.0).reshape(m, 4).max(axis=1)
    peak = np.pad(peak, (0, len(padded) - m), mode="edge")
    reach = int(0.004 * RATE)
    views = np.lib.stride_tricks.sliding_window_view(
        np.pad(peak, 2 * reach, mode="edge"), 2 * reach + 1)
    held = np.concatenate([v.max(axis=1) for v in np.array_split(views, 64)])
    gain = np.minimum(1.0, ceiling / np.maximum(held, 1e-9))
    window = np.hanning(2 * reach + 3)[1:-1]
    gain = np.convolve(gain, window / window.sum(), "valid")
    return x * gain[pad:pad + n]


# ----------------------------------------------------------------------------
# Items
# ----------------------------------------------------------------------------
@sound(-11.5)
def rocket_boost(rng):
    """As long as the boost of the zipper: ignition, roar and a dying flame."""
    t = times(3.9)
    n = len(t)

    def flame(s, f):
        cut = np.interp(s, [0, 0.12, 0.5, 2.8, 3.9], [900, 7000, 4200, 1700, 350])
        nozzle = np.interp(s, [0, 0.3, 3.9], [210, 330, 120])
        return low(f, cut, 2) * high(f, 45, 2) * (1.0 + 1.6 * bell(f, nozzle, 0.35))
    roar = moving(pink(rng, n), flame) * (1.0 + 0.28 * wander(rng, n, 22.0))

    # The jet tears the air, which gives short steep crackles
    def tear(r):
        s = np.arange(260)
        return r.uniform(0.3, 1.0) * r.standard_normal(260) * \
            np.exp(-s / r.uniform(18, 55))
    crackle = grains(rng, n, rng.random(170) ** 1.3 * 3.0 + 0.05, tear)
    crackle = shape(crackle, lambda f: bell(f, 1500, 1.0))
    whoosh = moving(rng.standard_normal(n), lambda s, f: bell(f, np.interp(
        s, [0, 0.35, 0.9], [350, 2600, 900]), 0.4))
    whoosh *= envelope(t, (0, 0), (0.06, 1), (0.3, 0.8), (0.9, 0))
    thump = sine(sweep(t, (0, 150), (0.12, 62), (0.5, 42))) * decay(t, 0.0, 0.16)
    body = envelope(t, (0, 0), (0.05, 1.0), (0.4, 0.85), (2.7, 0.62), (3.9, 0.0))
    # A quiet note makes it a machine and not only wind
    pipe = sum(sine(sweep(t, (0, 70 * k), (0.5, 104 * k), (3.9, 58 * k)), k) / k
               for k in (1, 2, 3, 5))
    x = body * (0.55 * roar + 0.16 * pipe) + 0.35 * body * level(crackle, 0.35)
    x += 0.4 * level(whoosh, 0.35) + 1.3 * thump
    return fade(room(rng, soft_clip(0.55 * x, 1.4), 0.7, 0.18), 0.002, 0.25)


@sound(-17.0, loop=True)
def helicopter_rescue(rng):
    """Two rotor blades, a turbine and the tail rotor."""
    beats = 62
    seconds = 5.6
    t = times(seconds)
    n = len(t)
    turns = t * beats / seconds + 0.02
    phase = turns % 1.0
    # A blade is loudest when it comes towards the listener
    slap = np.exp(-phase / 0.20) * np.clip(phase / 0.035, 0, 1)
    slap = shape(slap, lambda f: low(f, 220, 2))
    number = np.floor(turns).astype(int) % beats
    strength = 1.0 + 0.10 * (number % 2) + 0.07 * rng.standard_normal(beats)[number]
    strength = shape(strength, lambda f: low(f, 30, 1))
    thud = shape(rng.standard_normal(n), lambda f: bell(f, 130, 0.75))
    chop = shape(rng.standard_normal(n), lambda f: bell(f, 480, 0.8))
    swish = shape(rng.standard_normal(n), lambda f: bell(f, 2300, 0.8))
    x = slap * strength * (level(thud) + 0.62 * level(chop))
    late = np.roll(slap, int(0.018 * RATE))
    x += 0.24 * level(swish) * (late * strength + 0.06)
    # The tone of the whole blade, which small speakers can still play
    blade = sum(tone(t, 5 * beats / seconds * k, 0.7 * k) / k for k in (1, 2, 3))
    x += 0.55 * blade * slap * strength

    # Whole numbers of waves fit into the loop
    def whole(hz):
        return round(hz * seconds) / seconds
    flutter = 0.35 * np.sin(TAU * t * whole(5.0))
    turbine = sum(a * np.sin(TAU * whole(hz) * t + flutter * hz / 700.0)
                  for hz, a in ((710, 0.6), (1420, 0.35), (2135, 0.16)))
    tail = sum(tone(t, whole(66.0 * k), k * k) / k for k in range(1, 9))
    wash = shape(rng.standard_normal(n), lambda f: bell(f, 260, 1.3))
    x += 0.035 * turbine + 0.055 * tail * (0.6 + 0.4 * slap) + 0.10 * level(wash)
    return room(rng, soft_clip(0.45 * x, 1.1), 0.35, 0.12, loop=True)


@sound(-13.0)
def time_dialation(rng):
    """A clock gets slower and deeper and everything sinks with it."""
    t = times(3.5)
    n = len(t)
    rate = 0.30 + 0.70 * np.exp(-t / 0.75)
    x = np.zeros(n)
    # The clock. Its own time passes ever slower for the listener.
    own = np.cumsum(rate) / RATE
    for i in range(20):
        where = np.searchsorted(own, 0.10 + 0.115 * i)
        if where >= n:
            break
        s = np.maximum(own - own[where], 0.0)
        note = 1.0 if i % 2 == 0 else 0.76
        tick = sum(a * np.sin(TAU * hz * note * s) * np.exp(-s / d)
                   for hz, a, d in ((1750, 1.0, 0.022), (2890, 0.5, 0.014),
                                    (4400, 0.25, 0.008), (520, 0.8, 0.035)))
        tick[:where] = 0.0
        x += 0.55 * tick * np.clip(s / 0.0006, 0, 1) * (0.55 + 0.45 * rate[where])
    # A chord that sinks by the same factor
    glide = 0.5 + 0.5 * (rate - 0.30) / 0.70
    chord = np.zeros(n)
    for hz, a in ((110, 1.0), (165, 0.7), (220, 0.65), (277.2, 0.4), (330, 0.4),
                  (440, 0.22)):
        for detune in (-0.0035, 0.0035):
            chord += a * sine(hz * glide * (1.0 + detune), rng.uniform(0, TAU))
    chord *= 1.0 + 0.35 * sine(1.0 + 6.0 * rate)
    x += 0.13 * chord * envelope(t, (0, 0), (0.12, 1), (1.6, 0.9), (3.3, 0))
    sub = sine(sweep(t, (0, 96), (0.9, 52), (3.5, 41))) * \
        envelope(t, (0, 0), (0.08, 1), (2.0, 0.7), (3.3, 0))
    x += 0.42 * soft_clip(sub, 1.6)
    air = moving(pink(rng, n), lambda s, f: bell(f, 300 + 3200 * np.exp(
        -np.maximum(s, 0) / 0.7), 0.45))
    x += 0.20 * level(air, 0.6) * envelope(t, (0, 0), (0.1, 1), (1.2, 0.5), (3, 0))
    return fade(room(rng, x, 1.6, 0.35), 0.002, 0.3)


@sound(-10.5)
def asteriod_impact(rng):
    """A crack, the blow into the ground, a rumble and falling stones."""
    t = times(3.9)
    n = len(t)
    crack = shape(rng.standard_normal(n), lambda f: high(f, 700, 1) *
                  low(f, 7000, 1)) * decay(t, 0.0, 0.035)
    blow = sine(sweep(t, (0, 170), (0.07, 78), (0.35, 44), (1.5, 30)))
    blow = soft_clip(blow * 1.5, 2.2) * decay(t, 0.004, 0.42)
    second = sine(sweep(t, (0, 95), (0.11, 95), (0.5, 38)), 1.0) * \
        decay(t, 0.11, 0.30)

    def dust(s, f):
        s = np.maximum(s, 0.0)
        cut = 130 + 4300 * np.exp(-s / 0.20) + 600 * np.exp(-s / 0.9)
        return low(f, cut, 2) * high(f, 32, 2)
    blast = moving(pink(rng, n), dust)
    blast *= decay(t, 0.0, 0.28) + 0.42 * decay(t, 0.09, 0.95)
    blast *= 1.0 + 0.35 * wander(rng, n, 14.0)

    def stone(r):
        m = int(r.uniform(0.02, 0.09) * RATE)
        s = np.arange(m) / RATE
        hz = np.exp(r.uniform(np.log(140), np.log(900)))
        ring = np.sin(TAU * hz * s) * np.exp(-s / r.uniform(0.006, 0.02))
        grit = r.standard_normal(m) * np.exp(-s / r.uniform(0.004, 0.012))
        return r.uniform(0.15, 1.0) ** 2 * (ring + 0.5 * grit) * \
            np.clip(s / 0.001, 0, 1) * np.clip((m - np.arange(m)) / 200, 0, 1)
    stones = grains(rng, n, 0.35 + 2.6 * rng.beta(1.5, 2.6, 75), stone)
    stones = shape(stones, lambda f: low(f, 3200, 1)) * \
        envelope(t, (0, 0), (0.4, 1), (3.4, 0.35))
    x = 0.55 * crack + 0.95 * blow + 0.5 * second + 0.85 * blast + 0.33 * stones
    x = room(rng, soft_clip(0.62 * x, 1.7), 2.2, 0.30, cut=2500)
    return fade(x, 0.001, 0.5)


@sound(-14.0)
def photon_fire(rng):
    """A bright note that shoots up, like light that gets bluer."""
    t = times(0.55)
    n = len(t)
    f = sweep(t, (0, 620), (0.05, 1050), (0.22, 2500), (0.55, 3900))
    f = f * (1.0 + 0.012 * np.sin(TAU * 38 * t))
    x = np.zeros(n)
    for ratio, a, d in ((1.0, 1.0, 0.13), (1.5, 0.55, 0.10), (2.0, 0.30, 0.07),
                        (3.0, 0.13, 0.045)):
        x += a * sine(f * ratio, 1.3 * ratio) * decay(t, 0.0, d)
    spark = moving(rng.standard_normal(n), lambda s, f: bell(
        f, 2200 + 9000 * np.maximum(s, 0), 0.5), size=512)
    x += 0.30 * level(spark) * decay(t, 0.0, 0.05)
    x += 0.75 * sine(sweep(t, (0, 420), (0.05, 120))) * decay(t, 0.0, 0.035)
    # One echo gives it some room without a tail
    late = np.zeros(n)
    d = int(0.085 * RATE)
    late[d:] = x[:-d]
    x += 0.28 * shape(late, lambda f: low(f, 3500, 1))
    return fade(room(rng, x, 0.35, 0.22, cut=6000), 0.001, 0.12)


@sound(-11.5)
def antikarticle_fire(rng):
    """The mirror image of a shot: it swells first, and falls in pitch."""
    t = times(0.68)
    n = len(t)
    hit = 0.13
    swell = np.where(t < hit, np.exp((t - hit) / 0.045), 0.0)
    swell = shape(np.append(swell, np.zeros(n)), lambda f: low(f, 400, 1))[:n]
    air = moving(rng.standard_normal(n), lambda s, f: bell(
        f, np.interp(s, [0, hit, 0.6], [500, 3400, 500]), 0.55), size=512)
    x = 0.55 * level(air) * swell
    x += 0.6 * sine(sweep(t, (0, 190), (hit, 820), (0.6, 820))) * swell
    f = sweep(t, (0, 520), (hit, 520), (0.30, 170), (0.68, 82))
    body = sine(f) + 0.45 * sine(2.0 * f, 0.8) + 0.25 * sine(3.02 * f, 2.1)
    # It flutters, as if matter and antimatter cancelled each other in turn
    body *= 0.62 + 0.38 * np.sin(TAU * 31.0 * t)
    x += 0.62 * body * decay(t, hit, 0.15)
    x += soft_clip(sine(sweep(t, (0, 135), (hit, 135), (0.22, 64), (0.6, 46))),
                   1.8) * decay(t, hit, 0.12)
    x += 0.35 * level(shape(rng.standard_normal(n), lambda f: bell(
        f, 1300, 0.9))) * decay(t, hit, 0.045)
    return fade(room(rng, soft_clip(0.6 * x, 1.2), 0.45, 0.2), 0.004, 0.12)


@sound(-13.0)
def warpbubble_use(rng):
    """A bubble that is blown up around the kart: round, rising, wobbling."""
    t = times(0.95)
    n = len(t)
    wobble = np.cumsum(np.interp(t, [0, 0.6], [7, 17])) / RATE
    wobble = 1.0 + 0.045 * np.sin(TAU * wobble) * envelope(t, (0, 0.2), (0.4, 1))
    f = sweep(t, (0, 125), (0.12, 205), (0.55, 430), (0.95, 470)) * wobble
    # The mouth of the bubble opens, so more overtones come through
    opening = np.interp(t, [0, 0.45, 0.95], [1.2, 5.0, 2.0])
    x = np.zeros(n)
    for detune in (0.994, 1.0, 1.007):
        phase = TAU * np.cumsum(f * detune) / RATE + rng.uniform(0, TAU)
        for k in range(1, 8):
            x += np.sin(k * phase) * np.exp(-(k - 1) / opening) / 3.0 / k ** 0.6
    x *= 0.42 * envelope(t, (0, 0), (0.05, 0.9), (0.45, 1.0), (0.62, 0.55),
                         (0.85, 0))
    x += 0.35 * sine(sweep(t, (0, 300), (0.05, 900))) * decay(t, 0.0, 0.022)
    # It closes with a soft high ring
    for hz, a in ((1319, 0.16), (1976, 0.09), (2637, 0.05)):
        x += a * tone(t, hz) * decay(t, 0.50, 0.13)
    air = moving(rng.standard_normal(n), lambda s, f: bell(
        f, np.interp(s, [0, 0.55, 0.9], [400, 2700, 1200]), 0.4))
    x += 0.10 * level(air) * envelope(t, (0, 0), (0.4, 1), (0.8, 0))
    return fade(room(rng, x, 0.6, 0.25), 0.002, 0.15)


@sound(-13.0)
def black_hole_charge(rng):
    """A ring is filled for half a second, then it hums and fades."""
    t = times(1.35)
    n = len(t)
    full = 0.5
    grow = envelope(t, (0, 0.05), (full, 1.0), (0.75, 0.6), (1.3, 0))
    turn = np.cumsum(np.interp(t, [0, full, 1.35], [5, 21, 25])) / RATE
    spin = 0.60 + 0.40 * np.sin(TAU * turn)
    f = sweep(t, (0, 38), (full, 74), (1.35, 78))
    deep = soft_clip(sine(f) + 0.6 * sine(2 * f, 0.5) + 0.35 * sine(3 * f, 1.1), 1.7)
    x = 0.65 * deep * grow
    x += 0.30 * spin * grow * (sine(4 * f) + 0.7 * sine(6 * f, 1) +
                               0.45 * sine(9 * f, 2))
    # Air and dust are drawn in
    suck = moving(pink(rng, n), lambda s, f: bell(f, np.interp(
        s, [0, full, 1.35], [220, 1900, 500]), 0.5))
    x += 0.42 * level(suck) * spin * envelope(t, (0, 0), (full, 1), (0.6, 0.35),
                                              (1.2, 0))
    x += 0.55 * sine(sweep(t, (0, 110), (full, 110), (0.6, 55), (1.35, 45))) * \
        decay(t, full, 0.16)
    return fade(room(rng, soft_clip(0.6 * x, 1.1), 0.8, 0.22), 0.004, 0.25)


@sound(-12.0, loop=True, quality=10)
def black_hole_loop(rng):
    """A deep chord that turns, with a wind around the horizon."""
    t = times(4.0)
    n = len(t)
    # All frequencies are multiples of 0.25 Hz, so they fit into the 4 s
    x = np.zeros(n)
    for hz, a, turns in ((41.25, 0.8, 1), (55.0, 1.0, 0), (82.5, 0.75, 2),
                         (110.0, 0.55, 3), (110.5, 0.45, 0), (165.0, 0.32, 5),
                         (164.25, 0.26, 0), (220.5, 0.17, 4), (330.25, 0.09, 6),
                         (440.0, 0.045, 7)):
        a = a * (1.0 + 0.45 * np.sin(TAU * t * turns / 4.0 + hz))
        x += a * np.sin(TAU * hz * t + 0.37 * hz)
    x = soft_clip(0.45 * x, 1.6)

    def horizon(s, f):
        turn = np.sin(TAU * s)
        return (0.65 + 0.35 * turn) * bell(f, 420.0 * 2.0 ** (0.9 * turn), 0.40)
    wind = moving(pink(rng, n), horizon, loop=True)
    whisper = moving(rng.standard_normal(n), lambda s, f: bell(
        f, 1800.0 * 2.0 ** (0.5 * np.sin(TAU * s / 2.0 + 1.0)), 0.25), loop=True)
    rumble = shape(rng.standard_normal(n), lambda f: bell(f, 60, 0.5))
    x += 0.24 * level(wind) + 0.035 * level(whisper) + 0.10 * level(rumble)
    return room(rng, x, 1.2, 0.18, cut=2500, loop=True)


@sound(-10.0)
def black_hole_catch(rng):
    """Two bodies spiral into each other: the chirp of a gravitational wave,
    the merger, and the ringing of the new hole."""
    t = times(1.7)
    n = len(t)
    merge = 0.52
    left = np.maximum(merge - t, 0.0)
    f = np.minimum(46.0 * (left / merge + 1e-4) ** -0.375, 430.0)
    loud = np.where(t < merge, 0.25 + 0.75 * (f / 430.0) ** 0.66, 0.0)
    loud = shape(np.append(loud, np.zeros(n)), lambda f: low(f, 150, 1))[:n]
    chirp = sine(f) + 0.65 * sine(2 * f, 0.6) + 0.4 * sine(3 * f, 1.7) + \
        0.22 * sine(5 * f, 0.2)
    x = 0.75 * chirp * loud * envelope(t, (0, 0), (0.03, 1))
    fall = moving(pink(rng, n), lambda s, f: bell(f, np.interp(
        s, [0, merge, merge + 0.25, 1.7], [260, 3200, 300, 120]), 0.55))
    x += 0.50 * level(fall) * envelope(t, (0, 0.05), (merge, 1),
                                       (merge + 0.25, 0.3), (1.4, 0))
    ring = sine(sweep(t, (0, 300), (merge, 300), (merge + 0.1, 118), (1.7, 88)), 0.4)
    x += 0.55 * ring * decay(t, merge, 0.20)
    thud = soft_clip(sine(sweep(t, (0, 120), (merge, 120), (merge + 0.12, 50),
                                (1.7, 33))), 2.0)
    x += 1.15 * thud * decay(t, merge, 0.30)
    x += 0.4 * level(shape(rng.standard_normal(n), lambda f: bell(
        f, 900, 1.0))) * decay(t, merge, 0.035)
    return fade(room(rng, soft_clip(0.6 * x, 1.4), 1.3, 0.28, cut=3000), 0.003, 0.4)


@sound(-12.0)
def black_hole_release(rng):
    """The way back out: a pop, a rush of air upwards and a free, open chord."""
    t = times(1.4)
    n = len(t)
    x = soft_clip(sine(sweep(t, (0, 58), (0.10, 150), (0.4, 95))), 1.6) * \
        decay(t, 0.0, 0.13)
    x += 0.45 * level(shape(rng.standard_normal(n), lambda f: bell(
        f, 1000, 1.0))) * decay(t, 0.0, 0.030)
    rush = moving(pink(rng, n), lambda s, f: bell(f, np.interp(
        s, [0, 0.45, 1.4], [260, 3600, 5200]), 0.5))
    x += 0.42 * level(rush) * envelope(t, (0, 0.3), (0.18, 1), (0.5, 0.45), (1.1, 0))
    f = sweep(t, (0, 95), (0.42, 392), (1.4, 392))
    rise = sum(a * sine(k * f, k) for k, a in ((1, 1.0), (2, 0.5), (3, 0.22)))
    x += 0.34 * rise * envelope(t, (0, 0), (0.05, 1), (0.40, 0.8), (0.62, 0))
    for i, (hz, a) in enumerate(((392.0, 0.30), (587.3, 0.26), (784.0, 0.20),
                                 (1174.7, 0.11))):
        x += a * (tone(t, hz) + 0.3 * tone(t, 2.0 * hz, 1.0)) * \
            decay(t, 0.34 + 0.045 * i, 0.24)
    return fade(room(rng, soft_clip(0.62 * x, 1.1), 1.0, 0.28), 0.002, 0.35)


@sound(-16.0)
def maxwell_kick(rng):
    """One kick of the hot gas: a knock and a short sizzle. It comes often."""
    t = times(0.42)
    n = len(t)
    x = soft_clip(sine(sweep(t, (0, 260), (0.03, 125), (0.2, 72))), 1.7) * \
        decay(t, 0.0, 0.055)
    x += 0.35 * level(shape(rng.standard_normal(n), lambda f: bell(
        f, 750, 0.8))) * decay(t, 0.0, 0.018)

    # Molecules hit the kart one after the other. Their speeds follow the
    # distribution of Maxwell and Boltzmann, and the speed gives the pitch.
    def molecule(r):
        s = np.arange(int(0.03 * RATE)) / RATE
        hz = 900.0 * np.sqrt(np.sum(r.standard_normal(3) ** 2))
        return r.uniform(0.3, 1.0) * np.sin(TAU * hz * s) * \
            np.exp(-s / 0.0045) * np.clip(s / 0.0008, 0, 1)
    hits = grains(rng, n, 0.004 + np.minimum(rng.exponential(0.055, 42), 0.2), molecule)
    x += 0.38 * hits * envelope(t, (0, 1), (0.36, 0.3))
    sizzle = shape(rng.standard_normal(n), lambda f: bell(f, 3600, 0.5))
    x += 0.10 * level(sizzle) * decay(t, 0.0, 0.08)
    return fade(room(rng, x, 0.25, 0.15), 0.001, 0.1)


@sound(-13.0)
def asteroid_portal(rng):
    """The wormhole of an asteroid: it opens for 0.4 s, something falls out of
    it, and it closes in another 0.8 s."""
    t = times(1.6)
    n = len(t)
    out = 0.4
    f = sweep(t, (0, 130), (out, 390), (0.6, 370), (1.6, 105))
    turn = np.cumsum(np.interp(t, [0, out, 1.6], [6, 19, 7])) / RATE
    spin = 0.62 + 0.38 * np.sin(TAU * turn)
    body = np.zeros(n)
    # Overtones that don't fit together sound like glass and metal
    for ratio, a in ((1.0, 1.0), (1.51, 0.6), (2.24, 0.42), (3.17, 0.26),
                     (4.43, 0.15), (6.1, 0.08)):
        body += a * sine(f * ratio * (1.0 + 0.006 * np.sin(TAU * turn * 0.5 + ratio)),
                         rng.uniform(0, TAU))
    size = envelope(t, (0, 0), (0.06, 0.45), (out, 1.0), (0.8, 0.55), (1.35, 0))
    x = 0.30 * body * size * spin
    x += 0.45 * soft_clip(sine(0.25 * f) + 0.6 * sine(0.5 * f, 1), 1.5) * size
    air = moving(pink(rng, n), lambda s, f: bell(f, np.interp(
        s, [0, out, 1.6], [350, 2800, 300]), 0.5))
    x += 0.36 * level(air) * size * spin
    x += 0.8 * sine(sweep(t, (0, 190), (out, 190), (out + 0.15, 70), (1.6, 50))) * \
        decay(t, out, 0.13)
    x += 0.28 * level(shape(rng.standard_normal(n), lambda f: bell(
        f, 1500, 0.9))) * decay(t, out, 0.05)
    return fade(room(rng, soft_clip(0.62 * x, 1.1), 1.0, 0.28), 0.004, 0.35)


@sound(-16.0)
def grab_collectable(rng):
    """Two soft notes on wooden bars. It is heard all the time in a race, so it
    is short, not loud and has little treble."""
    t = times(0.55)
    n = len(t)
    x = np.zeros(n)
    for start, hz, a in ((0.0, 659.3, 0.8), (0.075, 987.8, 1.0)):
        s = np.maximum(t - start, 0.0)
        for ratio, b, d in ((1.0, 1.0, 0.12), (2.0, 0.16, 0.08), (3.93, 0.20, 0.030),
                            (9.1, 0.035, 0.008)):
            x += a * b * np.sin(TAU * hz * ratio * s) * decay(t, start, d)
        knock = shape(rng.standard_normal(n), lambda f: bell(f, 1300, 0.6))
        x += 0.10 * a * level(knock) * decay(t, start, 0.006)
    x += 0.12 * tone(t, 1975.5) * decay(t, 0.09, 0.14)
    return fade(room(rng, x, 0.4, 0.16, cut=4000), 0.0005, 0.12)


# ----------------------------------------------------------------------------
# Tracks and cut scenes
# ----------------------------------------------------------------------------
@sound(-13.0)
def dark(rng):
    """Something dark comes closer in the last scene, and goes again."""
    t = times(6.2)
    n = len(t)
    x = np.zeros(n)
    for hz, a in ((36.7, 0.7), (73.4, 1.0), (77.8, 0.55), (110.0, 0.6),
                  (146.8, 0.42), (155.6, 0.32), (233.1, 0.18), (311.1, 0.08)):
        drift = 1.0 + 0.004 * wander(rng, n, 0.7)
        slow = 1.0 + 0.4 * wander(rng, n, 1.1)
        x += a * slow * sine(hz * drift, rng.uniform(0, TAU))
    swell = envelope(t, (0, 0), (0.9, 1), (2.8, 0.95), (4.4, 0.45), (6.1, 0))
    x = soft_clip(0.40 * x, 1.7) * swell
    wind = moving(pink(rng, n), lambda s, f: bell(f, 230.0 * 2.0 ** (
        1.1 * np.sin(TAU * s / 3.1)), 0.55))
    x += 0.24 * level(wind) * swell * (1.0 + 0.3 * wander(rng, n, 3.0))
    breath = moving(rng.standard_normal(n), lambda s, f: bell(
        f, np.interp(s, [0, 2.6, 6.2], [700, 2400, 500]), 0.35))
    x += 0.045 * level(breath) * envelope(t, (0, 0), (2.6, 1), (4.5, 0))
    return fade(room(rng, x, 2.6, 0.35, cut=1800), 0.05, 0.6)


@sound(-20.0, folder="stk-assets/tracks/introcutscene")
def button(rng):
    """A key of a machine is pressed and released, and the machine answers."""
    t = times(1.6)
    n = len(t)
    x = np.zeros(n)
    for start, a, pitch in ((0.09, 1.0, 1.0), (0.13, 0.35, 1.5), (0.44, 0.75, 1.22)):
        s = np.maximum(t - start, 0.0)
        for hz, b, d in ((240, 0.9, 0.012), (1150, 0.6, 0.007), (2700, 0.4, 0.004),
                         (4900, 0.2, 0.002)):
            x += a * b * np.sin(TAU * hz * pitch * s) * decay(t, start, d)
        click = shape(rng.standard_normal(n), lambda f: bell(f, 2500, 0.9))
        x += 0.28 * a * level(click) * decay(t, start, 0.005)
    for start, hz in ((0.50, 740.0), (0.60, 1109.0)):
        x += 0.17 * (tone(t, hz) + 0.25 * tone(t, 2 * hz)) * decay(t, start, 0.17)
    return fade(room(rng, x, 0.5, 0.18), 0.01, 0.3)


@sound(-31.0, folder="stk-assets/tracks/hole_drop", loop=True, quality=4)
def rain(rng):
    """Steady rain: a hiss from far away and single drops nearby."""
    n = len(times(20.0))
    far = shape(rng.standard_normal(n), lambda f: high(f, 500, 1) * low(f, 6500, 1) *
                (1.0 + 0.8 * bell(f, 1500, 0.9)))
    far = level(far) * (1.0 + 0.07 * wander(rng, n, 0.6))

    def drop(r):
        s = np.arange(int(0.022 * RATE)) / RATE
        hz = np.exp(r.uniform(np.log(700), np.log(5200)))
        ring = np.sin(TAU * hz * s * (1.0 + 9.0 * s)) * \
            np.exp(-s / r.uniform(0.0012, 0.0055))
        splash = r.standard_normal(len(s)) * np.exp(-s / 0.0011)
        return 0.9 * r.uniform(0.2, 1.0) ** 3 * (ring + 0.55 * splash) * \
            np.clip(s / 0.0003, 0, 1)
    near = grains(rng, n, rng.random(5200) * 20.0, drop, loop=True)
    gutter = shape(rng.standard_normal(n), lambda f: bell(f, 380, 0.6))
    x = 0.42 * far + 1.9 * near + 0.05 * level(gutter)
    return room(rng, 0.2 * x, 0.5, 0.15, loop=True)


# ----------------------------------------------------------------------------
# Engines: changed copies of engine_small.ogg and engine_large.ogg
# ----------------------------------------------------------------------------
def joined(x, n, m):
    """Cuts n samples out of x whose end fits to their start. The m samples
    after the cut are blended into the start, at the place where both are most
    alike. Otherwise the notes of a motor would cancel each other there."""
    best = (-2.0, 0)
    for s in range(0, len(x) - n - m + 1, 5):
        a, b = x[s:s + m], x[s + n:s + n + m]
        r = np.dot(a, b) / np.sqrt(np.dot(a, a) * np.dot(b, b) + 1e-12)
        best = max(best, (r, s))
    r, s = best
    out = x[s:s + n].copy()
    up = np.sin(0.5 * np.pi * (np.arange(m) + 0.5) / m)
    down = up[::-1]
    # Keeps the power even, also if both parts are partly the same
    even = np.sqrt(1.0 + 2.0 * max(r, 0.0) * up * down)
    out[:m] = (out[:m] * up + x[s + n:s + n + m] * down) / even
    return out


def motor(name, pitch, n):
    """Reads an engine sound and gives a loop of n samples in another pitch."""
    data = subprocess.run(["ffmpeg", "-v", "error", "-i",
        os.path.join(ROOT, SFX, name + ".ogg"), "-ac", "1", "-ar", str(RATE),
        "-f", "f32le", "-"], check=True, stdout=subprocess.PIPE).stdout
    x = np.frombuffer(data, np.float32).astype(float)
    m = int(0.12 * RATE)
    x = joined(x, len(x) - m - 3000, m)
    # A longer or shorter spectrum changes the speed of the loop
    size = int(round(len(x) / pitch))
    spectrum = np.fft.rfft(x)
    out = np.zeros(size // 2 + 1, complex)
    k = min(len(out), len(spectrum))
    out[:k] = spectrum[:k]
    x = np.fft.irfft(out, size)
    x = np.tile(x, (n + m + 3000) // size + 1)[:n + m + 3000]
    return level(joined(x, n, m))


def engine(small, large, colour, beat=0.0, depth=0.0, drive=1.0):
    """Mixes both engines to a loop of 4 s.
     small, large: Volume and pitch.
     colour:       Gain for each frequency.
     beat, depth:  How often a second and how much the motor pulses.
    """
    t = times(4.0)
    n = len(t)
    x = np.zeros(n)
    for (volume, pitch), name in ((small, "engine_small"), (large, "engine_large")):
        if volume > 0.0:
            x += volume * motor(name, pitch, n)
    x = level(shape(x, lambda f: colour(f) * high(f, 38, 2)))
    if depth > 0.0:
        x *= 1.0 + depth * np.sin(TAU * beat * t) + \
            0.4 * depth * np.sin(TAU * 2 * beat * t + 1.0)
    return soft_clip(0.30 * x, drive)


ENGINE = dict(target=-12.0, loop=True)
NONE = (0.0, 1.0)


@sound(**ENGINE)
def engine_maxwell(rng):
    """Light, with a trace of an electric motor."""
    x = engine((1.0, 1.14), NONE, lambda f: 1 + 0.7 * bell(f, 1500, 0.8), drive=1.2)
    t = times(4.0)
    whine = sum(a * tone(t, hz, hz) for hz, a in
                ((912.0, 0.5), (916.0, 0.35), (1824.0, 0.25), (2736.0, 0.10)))
    return x + 0.032 * whine


@sound(**ENGINE)
def engine_newton(rng):
    """Light, but soft and old: little treble, and it putters."""
    return engine((1.0, 1.07), NONE, lambda f: low(f, 1500, 1) *
                  (1 + 0.8 * bell(f, 330, 0.5)), beat=14.0, depth=0.30, drive=1.4)


@sound(**ENGINE)
def engine_planck(rng):
    """The smallest and highest one."""
    return engine((1.0, 1.20), NONE, lambda f: high(f, 130, 1) *
                  (1 + 0.9 * bell(f, 950, 0.6)), beat=24.0, depth=0.18, drive=1.2)


@sound(**ENGINE)
def engine_curie(rng):
    """Medium, clear and even."""
    return engine((1.0, 1.04), (0.25, 1.15), lambda f: (1 + 0.8 * bell(f, 620, 0.5)) *
                  low(f, 5500, 1), drive=1.2)


@sound(**ENGINE)
def engine_einstein(rng):
    """Medium, round, both motors together."""
    return engine((0.75, 0.94), (0.65, 1.06), lambda f: (1 + 0.6 * bell(f, 240, 0.6)) *
                  low(f, 3200, 1), beat=9.0, depth=0.14, drive=1.3)


@sound(**ENGINE)
def engine_minkowski(rng):
    """Medium, the sporty one."""
    return engine((1.0, 0.98), (0.35, 0.95), lambda f: 1 + 0.9 * bell(f, 1050, 0.45) +
                  0.5 * bell(f, 2600, 0.5), beat=32.0, depth=0.20, drive=2.0)


@sound(**ENGINE)
def engine_feynman(rng):
    """Heavy: a van whose motor shakes."""
    return engine((0.40, 0.86), (1.0, 0.97), lambda f: (1 + 0.8 * bell(f, 180, 0.5)) *
                  low(f, 4000, 1), beat=11.0, depth=0.34, drive=1.7)


@sound(**ENGINE)
def engine_oppenheimer(rng):
    """The deepest one."""
    return engine((0.55, 0.80), (1.0, 0.85), lambda f: (1 + bell(f, 105, 0.5)) *
                  low(f, 2300, 1), beat=7.0, depth=0.16, drive=1.6)


@sound(quality=10, **ENGINE)
def engine_noether(rng):
    """The kart has no wheels, so it hums, with a motor far behind it."""
    x = level(engine(NONE, (1.0, 0.90), lambda f: low(f, 520, 2)), 0.45)
    t = times(4.0)
    hum = np.zeros(len(x))
    for k, a in ((1, 0.8), (2, 1.0), (3, 0.5), (4, 0.55), (5, 0.16), (6, 0.24),
                 (8, 0.13), (12, 0.05)):
        # Three voices. All are multiples of 0.25 Hz, because the loop has 4 s.
        for shift, b in ((0.0, 1.0), (0.5, 0.3), (-0.75, 0.25)):
            hum += a * b * tone(t, (73.5 + shift) * k, 1.7 * k + 3.0 * shift)
    hum = level(hum) * (1.0 + 0.10 * np.sin(TAU * 6.0 * t))
    air = moving(rng.standard_normal(len(x)), lambda s, f: bell(
        f, 1300.0 * 2.0 ** (0.35 * np.sin(TAU * s / 2.0)), 0.35), loop=True)
    return soft_clip(0.30 * (hum + x + 0.10 * level(air)), 1.2)


# ----------------------------------------------------------------------------
# Measuring and writing
# ----------------------------------------------------------------------------
def measure(path, loop=False):
    """Returns the loudness in LUFS and the true peak in dBTP of a file. Short
    sounds are followed by silence, because one block of the meter has 0.4 s."""
    pad = "" if loop else "apad=pad_dur=0.5,"
    log = subprocess.run(["ffmpeg", "-hide_banner", "-nostats", "-loglevel",
        "verbose", "-i", path, "-map", "0:a:0", "-af",
        pad + "ebur128=peak=true:framelog=verbose", "-f", "null", "-"],
        stderr=subprocess.PIPE, encoding="utf-8", errors="replace").stderr
    momentary = [float(m) for m in re.findall(r"M:\s*(-?[\d.]+)", log)]
    summary = log[log.rfind("Summary"):]
    integrated = float(re.search(r"I:\s+(-?[\d.]+)", summary).group(1))
    peak = float(re.search(r"Peak:\s+(-?[\d.]+)", summary).group(1))
    return (integrated if loop else max(momentary)), peak


def encode(x, path, quality, title):
    # bitexact: no version of ffmpeg and no random number gets into the file
    subprocess.run(["ffmpeg", "-y", "-v", "error", "-f", "f32le", "-ar", str(RATE),
        "-ac", "1", "-i", "-", "-map_metadata", "-1", "-c:a", "libvorbis",
        "-q:a", str(quality), "-fflags", "+bitexact", "-flags:a", "+bitexact",
        "-metadata:s:a:0", "title=" + title,
        "-metadata:s:a:0", "comment=Made by tools/generate_sfx.py of Minkowski Kart",
        path], input=x.astype(np.float32).tobytes(), check=True)


def write(name, out):
    function, target, folder, loop, quality = SOUNDS[name]
    x = function(np.random.default_rng(zlib.crc32(name.encode())))
    if loop:
        # Start where the wave crosses zero, so that the first play is clean too
        rising = np.flatnonzero((x <= 0) & (np.roll(x, -1) > 0))
        x = np.roll(x, -int(rising[0]) if len(rising) else 0)
    else:
        x = fade(x - np.mean(x), 0.0005, 0.01)
    folder = out or os.path.join(ROOT, folder)
    os.makedirs(folder, exist_ok=True)
    path = os.path.join(folder, name + ".ogg")
    # The limiter and the codec change loudness and peak, so approach them
    gain, ceiling = 0.3 / np.sqrt(np.mean(x * x)), 10 ** ((MAX_PEAK - 0.5) / 20)
    for _ in range(8):
        y = limit(x * gain, ceiling, loop)
        encode(y, path, quality, name)
        loudness, peak = measure(path, loop)
        if peak <= MAX_PEAK and abs(loudness - target) < 0.15:
            break
        if peak > MAX_PEAK:
            ceiling *= 10 ** ((MAX_PEAK - peak - 0.1) / 20)
        gain *= 10 ** ((target - loudness) / 20)
    reduced = 20 * np.log10(np.max(np.abs(x * gain)) / np.max(np.abs(y)))
    print("%-20s %5.2f s  %6.1f LUFS (wanted %5.1f)  %5.1f dBTP  limiter %.1f dB" %
          (name, len(x) / RATE, loudness, target, peak, reduced), flush=True)
    return peak <= MAX_PEAK


def main():
    parser = argparse.ArgumentParser(description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("names", nargs="*", help="sounds to make, default: all")
    parser.add_argument("--out", help="write to this folder instead of stk-assets")
    parser.add_argument("--list", action="store_true", help="only show the names")
    args = parser.parse_args()
    unknown = [name for name in args.names if name not in SOUNDS]
    if unknown:
        parser.error("unknown sounds: " + ", ".join(unknown))
    if args.list:
        for name, (_, target, folder, loop, _) in SOUNDS.items():
            print("%-20s %6.1f LUFS  %s%s" % (name, target, folder,
                                              ", loop" if loop else ""))
        return 0
    good = [write(name, args.out) for name in args.names or SOUNDS]
    return 0 if all(good) else 1


if __name__ == "__main__":
    sys.exit(main())
