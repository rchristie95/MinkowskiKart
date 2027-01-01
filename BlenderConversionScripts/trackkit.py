#!/usr/bin/env python3
"""Shared tools for the scripts that generate race tracks. The manual with an
example and all pitfalls is doc/track-sketches/TRACKKIT.md.

Needs numpy. Pillow is only needed for text, JPEG and GLB files, Blender only to
reduce the polygons of a GLB file.

  python trackkit.py validate stk-assets/tracks/NAME
  python trackkit.py picture stk-assets/tracks/NAME from_above.jpg
  python trackkit.py glb MODEL.glb OUTPUT_DIR NAME --size 3 --polygons 1500

Coordinates are those of the game: x right, y up, z forwards (left-handed), in
metres. A triangle a, b, c is seen from the side to which cross(b-a, c-a) points.
"""

from __future__ import annotations

import argparse
import io
import json
import math
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import xml.etree.ElementTree as ET
import zlib
from pathlib import Path
from xml.sax.saxutils import quoteattr

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
TRACKS = ROOT / "stk-assets" / "tracks"
MUSIC = ROOT / "stk-assets" / "music"
FONTS = ROOT / "data" / "ttf"

Y = np.array([0.0, 1.0, 0.0])
MAX_VERTICES = 60000        # of 65535, the limit of the 16 bit indices
QUAD_LENGTH = 6.0           # a turn of 0.1 rad per quad is a corner for the AI
MAX_SLOPE = 0.15
MIN_RADIUS = 17.0
MIN_CLEARANCE = 5.5
MAX_FOLDER_MB = 40.0


# --------------------------------------------------------------------------- #
# Vectors
# --------------------------------------------------------------------------- #
def unit(v, fallback=(0.0, 1.0, 0.0)):
    v = np.asarray(v, float)
    length = np.linalg.norm(v, axis=-1, keepdims=True)
    return np.where(length > 1e-9, v / np.maximum(length, 1e-9), fallback)


def dot(a, b):
    return np.sum(np.asarray(a) * np.asarray(b), axis=-1)


def heading(forward):
    """The angle of <start h=""> and of hpr="0 h 0", in degrees."""
    return math.degrees(math.atan2(forward[0], forward[2]))


def basis(forward, up=Y):
    """3x3 matrix with the columns right, up, forwards."""
    forward = unit(forward)
    right = unit(np.cross(up, forward), (1.0, 0.0, 0.0))
    return np.column_stack([right, np.cross(forward, right), forward])


def hpr(forward, up=Y):
    """The hpr attribute of an object whose z axis points forwards. The engine
    turns around x, then y, then z."""
    r = basis(forward, up)
    y = math.asin(max(-1.0, min(1.0, -r[2, 0])))
    x = math.atan2(r[2, 1], r[2, 2])
    z = math.atan2(r[1, 0], r[0, 0])
    if abs(r[2, 0]) > 0.99999:          # x and z turn around the same axis
        x, z = math.atan2(-r[1, 2], r[1, 1]), 0.0
    return tuple(math.degrees(a) for a in (x, y, z))


def matrix(position=(0, 0, 0), forward=(0, 0, 1), up=Y, scale=1.0):
    """4x4 matrix that places a mesh, see Mesh.moved and copies."""
    m = np.eye(4)
    m[:3, :3] = basis(forward, up) * np.asarray(scale, float)
    m[:3, 3] = position
    return m


def turned(position=(0, 0, 0), h=0.0, scale=1.0):
    a = math.radians(h)
    return matrix(position, (math.sin(a), 0.0, math.cos(a)), Y, scale)


def fmt(v, digits=3):
    return " ".join(f"{x + 0.0:.{digits}f}" for x in v)


def smoothstep(t):
    t = np.clip(t, 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def keys(s, points, length=None, smooth=True):
    """Values along the way. points: (metre, value), ... in rising order. With
    length the way is closed, and the last value goes over into the first."""
    points = sorted((float(a), b) for a, b in points)
    x = np.array([p[0] for p in points])
    v = np.array([p[1] for p in points], float)
    if length:
        x = np.concatenate([[x[-1] - length], x, [x[0] + length]])
        v = np.concatenate([v[-1:], v, v[:1]])
    s = np.asarray(s, float)
    if len(x) == 1:
        return np.full(s.shape, v[0])
    i = np.clip(np.searchsorted(x, s, "right") - 1, 0, len(x) - 2)
    t = np.clip((s - x[i]) / np.maximum(x[i + 1] - x[i], 1e-9), 0.0, 1.0)
    return v[i] + (v[i + 1] - v[i]) * (smoothstep(t) if smooth else t)


def gaussian(values, sigma, closed):
    """Smooths along the first axis, sigma in samples."""
    if sigma < 0.05:
        return np.array(values, float)
    values = np.asarray(values, float)
    r = min(int(math.ceil(3 * sigma)), len(values) - 1)
    k = np.exp(-0.5 * (np.arange(-r, r + 1) / sigma) ** 2)
    k /= k.sum()
    if closed:
        ends = values[-r:], values[:r]
    else:                   # mirrored at the ends, so that they stay in place
        ends = (2 * values[:1] - values[r:0:-1],
                2 * values[-1:] - values[-2:-r - 2:-1])
    padded = np.concatenate([ends[0], values, ends[1]]) if r else values
    return np.stack([np.convolve(c, k, "valid")
                     for c in padded.reshape(len(padded), -1).T], -1
                    ).reshape(values.shape)


# --------------------------------------------------------------------------- #
# Centre lines
# --------------------------------------------------------------------------- #
class Path3:
    """Centre line of a road, sampled at equal distances.

    p, t, side, up: position, driving direction, right and up of each sample
    s: metres from the start, width: of the road, bank: degrees, > 0 leans right
    """

    def __init__(self, points, closed=True, width=12.0, bank=0.0, up=None):
        self.p = np.asarray(points, float)
        self.closed = closed
        n = len(self.p)
        self.width = np.broadcast_to(np.asarray(width, float), (n,)).copy()
        self.bank = np.broadcast_to(np.asarray(bank, float), (n,)).copy()
        self._up = None if up is None or isinstance(up, str) else \
            np.broadcast_to(np.asarray(up, float), (n, 3)).copy()
        self._transport = isinstance(up, str) and up == "transport"
        self.update()

    # ---- making one ----
    @classmethod
    def through(cls, points, closed=True, spacing=2.0, smooth=0.0, width=12.0,
                bank=0.0, up=None, curve=True):
        """A smooth line through points (x, y, z). width, bank (one per point or
        one for all) and up (a vector per point, a fixed one or "transport") are
        blended between them. smooth: metres over which corners are rounded.
        curve=False joins the points with straight lines, for dense points."""
        q = np.asarray(points, float)
        n = len(q)
        extra = [np.broadcast_to(np.asarray(v, float), (n,)) for v in (width, bank)]
        vector = up is not None and not isinstance(up, str)
        columns = [q] + [e[:, None] for e in extra]
        if vector:
            columns.append(np.broadcast_to(np.asarray(up, float), (n, 3)))
        data = np.concatenate(columns, 1)
        if closed and np.linalg.norm(q[0] - q[-1]) < 1e-6:
            data = data[:-1]
        if curve:
            data = _catmull_rom(data, closed)
        data = _equal_steps(data, closed, spacing)
        if smooth:
            data = gaussian(data, smooth / spacing, closed)
            data = _equal_steps(data, closed, spacing)
        return cls(data[:, :3], closed, data[:, 3], data[:, 4],
                   data[:, 5:8] if vector else up)

    def update(self):
        """Computes the frames again. Needed after p, width or bank changed."""
        p, n = self.p, len(self.p)
        after = np.roll(p, -1, 0) if self.closed else np.concatenate(
            [p[1:], 2 * p[-1:] - p[-2:-1]])
        before = np.roll(p, 1, 0) if self.closed else np.concatenate(
            [2 * p[:1] - p[1:2], p[:-1]])
        self.t = unit(after - before, (0.0, 0.0, 1.0))
        steps = np.linalg.norm(after - p, axis=1)
        if not self.closed:
            steps = steps[:-1]
        self.s = np.concatenate([[0.0], np.cumsum(steps)])[:n]
        self.length = float(steps.sum())
        up = self._up if self._up is not None else np.broadcast_to(Y, p.shape)
        if self._transport:
            up = self._transported()
        side = unit(np.cross(up, self.t), (1.0, 0.0, 0.0))
        normal = np.cross(self.t, side)
        a = np.radians(self.bank)[:, None]
        self.side = side * np.cos(a) - normal * np.sin(a)
        self.up = normal * np.cos(a) + side * np.sin(a)
        return self

    def _transported(self):
        """Up vectors that turn as little as possible, for loops and spirals."""
        up = np.empty_like(self.p)
        u = Y - self.t[0] * self.t[0][1]
        up[0] = unit(u if np.linalg.norm(u) > 0.01 else np.array([0, 0, 1.0]))
        for i in range(1, len(up)):
            u = up[i - 1] - self.t[i] * dot(up[i - 1], self.t[i])
            up[i] = unit(u)
        if self.closed:         # spread the twist that is left over the lap
            side = np.cross(up[0], self.t[0])
            last = up[-1] - self.t[0] * dot(up[-1], self.t[0])
            twist = math.atan2(dot(last, side), dot(last, up[0]))
            a = -twist * self.s / self.length
            up = up * np.cos(a)[:, None] + np.cross(up, self.t) * np.sin(a)[:, None]
        return up

    # ---- using one ----
    def __len__(self):
        return len(self.p)

    @property
    def half(self):
        return self.width * 0.5

    @property
    def spacing(self):
        return self.length / (len(self) if self.closed else len(self) - 1)

    def index(self, s):
        """The sample next to metre s."""
        i = int(round(s / self.spacing))
        return i % len(self) if self.closed else max(0, min(len(self) - 1, i))

    def at(self, s, lateral=0.0, lift=0.0):
        """Point at metre s, lateral metres to the right and lift above."""
        return self.frame(s)[0] + self.frame(s)[1] @ np.array([lateral, lift, 0.0])

    def frame(self, s):
        """Position and 3x3 matrix with the columns side, up, t at metre s."""
        x = s / self.spacing
        n = len(self)
        x = x % n if self.closed else max(0.0, min(n - 1.0, x))
        i = int(x) if self.closed else min(int(x), n - 2)
        j, f = (i + 1) % n, x - i
        p, t, up = ((1 - f) * a[i] + f * a[j] for a in (self.p, self.t, self.up))
        return p, basis(t, up)

    def matrix(self, s, lateral=0.0, lift=0.0, back=False, scale=1.0):
        """Places a mesh on the road at metre s. back: it looks to the drivers."""
        p, m = self.frame(s)
        f = -m[:, 2] if back else m[:, 2]
        return matrix(p + m @ np.array([lateral, lift, 0.0]), f, m[:, 1], scale)

    def offset(self, lateral, lift=0.0):
        """Points beside every sample. The arguments may be arrays."""
        lateral, lift = (np.broadcast_to(np.asarray(v, float), (len(self),))[:, None]
                         for v in (lateral, lift))
        return self.p + self.side * lateral + self.up * lift

    def beside(self, lateral, lift=0.0, width=None):
        """A second line at a distance, e.g. for a pipe next to the road."""
        path = Path3(self.offset(lateral, lift), self.closed,
                     self.width if width is None else width, 0.0, self.up)
        return path

    def resampled(self, spacing):
        data = np.concatenate([self.p, self.width[:, None], self.bank[:, None],
                               self._base_up()], 1)
        data = _equal_steps(data, self.closed, spacing)
        return Path3(data[:, :3], self.closed, data[:, 3], data[:, 4], data[:, 5:8])

    def _base_up(self):
        a = np.radians(self.bank)[:, None]
        return self.up * np.cos(a) - self.side * np.sin(a)

    def part(self, s0, s1):
        """The piece from metre s0 to s1 as an open line. On a closed line s1 may
        be larger than the length, or s0 negative."""
        n, d = len(self), self.spacing
        i = np.arange(int(round(s0 / d)), int(round(s1 / d)) + 1)
        i = i % n if self.closed else i[(i >= 0) & (i < n)]
        return Path3(self.p[i], False, self.width[i], self.bank[i],
                     self._base_up()[i])

    def rotated(self, s):
        """The same closed line with its start at metre s."""
        i = self.index(s)
        r = lambda a: np.roll(a, -i, 0)
        return Path3(r(self.p), True, r(self.width), r(self.bank), r(self._base_up()))

    def reversed(self):
        return Path3(self.p[::-1], self.closed, self.width[::-1], -self.bank[::-1],
                     self._base_up()[::-1])

    def set(self, width=None, bank=None, height=None, smooth=True):
        """Values from keys: lists of (metre, value). See the function keys."""
        length = self.length if self.closed else None
        if width is not None:
            self.width = keys(self.s, width, length, smooth)
        if bank is not None:
            self.bank = keys(self.s, bank, length, smooth)
        if height is not None:
            self.p[:, 1] = keys(self.s, height, length, smooth)
        return self.update()

    def slope(self):
        """Climb per metre of ground (0.1 is 10 %)."""
        return self.t[:, 1] / np.maximum(np.hypot(self.t[:, 0], self.t[:, 2]), 1e-6)

    def curvature(self):
        """1/radius of the corners as the driver feels them, > 0 to the right."""
        d = np.roll(self.t, -1, 0) - np.roll(self.t, 1, 0)
        if not self.closed:
            d = np.gradient(self.t, axis=0) * 2
        return dot(d, self.side) / (2 * self.spacing)

    def bend(self):
        """1/radius of hills, > 0 where the road curves up (dips). On a crest
        karts take off if speed squared * -bend is more than 9.8."""
        d = np.roll(self.t, -1, 0) - np.roll(self.t, 1, 0)
        if not self.closed:
            d = np.gradient(self.t, axis=0) * 2
        return dot(d, self.up) / (2 * self.spacing)

    def nearest(self, points):
        """For each point: metre, lateral distance and height over the road."""
        points = np.atleast_2d(np.asarray(points, float))
        i = _nearest(points, self.p)
        d = points - self.p[i]
        along = dot(d, self.t[i])
        d = d - self.t[i] * along[:, None]
        return self.s[i] + along, dot(d, self.side[i]), dot(d, self.up[i])

    def covers(self, points, margin=0.0, height=2.0):
        """Which points are on this road."""
        points = np.atleast_2d(np.asarray(points, float))
        i = _nearest(points, self.p)
        d = points - self.p[i]
        ends = np.abs(dot(d, self.t[i])) <= self.spacing
        return (ends & (np.abs(dot(d, self.side[i])) <= self.half[i] + margin) &
                (np.abs(dot(d, self.up[i])) < height))

    def clear_of(self, others, lateral, margin=0.0):
        """For the mask of sweep: the intervals where the line at lateral (e.g.
        path.half for the right edge) isn't on one of the other roads."""
        points = self.offset(lateral)
        free = np.ones(len(self), bool)
        for other in others:
            free &= ~other.covers(points, margin)
        return free & np.roll(free, -1) if self.closed else free[:-1] & free[1:]


def _nearest(points, targets):
    out = np.empty(len(points), int)
    for a in range(0, len(points), 512):
        d = points[a:a + 512, None] - targets[None]
        out[a:a + 512] = np.argmin(np.einsum("ijk,ijk->ij", d, d), 1)
    return out


def _catmull_rom(data, closed, steps=24):
    """Centripetal, so there are no loops where points are close together."""
    n = len(data)
    if closed:
        q = np.concatenate([data[-1:], data, data[:2]])
    else:
        q = np.concatenate([2 * data[:1] - data[1:2], data,
                            2 * data[-1:] - data[-2:-1]])
    out = []
    for i in range(1, (n if closed else n - 1) + 1):
        p = q[i - 1:i + 3]
        k = np.maximum(np.linalg.norm(np.diff(p[:, :3], axis=0), axis=1), 1e-6) ** 0.5
        t0, t1 = 0.0, k[0]
        t2 = t1 + k[1]
        t3 = t2 + k[2]
        t = np.linspace(t1, t2, steps, endpoint=False)[:, None]
        a1 = (t1 - t) / (t1 - t0) * p[0] + (t - t0) / (t1 - t0) * p[1]
        a2 = (t2 - t) / (t2 - t1) * p[1] + (t - t1) / (t2 - t1) * p[2]
        a3 = (t3 - t) / (t3 - t2) * p[2] + (t - t2) / (t3 - t2) * p[3]
        b1 = (t2 - t) / (t2 - t0) * a1 + (t - t0) / (t2 - t0) * a2
        b2 = (t3 - t) / (t3 - t1) * a2 + (t - t1) / (t3 - t1) * a3
        out.append((t2 - t) / (t2 - t1) * b1 + (t - t1) / (t2 - t1) * b2)
    if not closed:
        out.append(data[-1:])
    return np.concatenate(out)


def _equal_steps(data, closed, spacing):
    """Resamples by the length of the first three columns."""
    if closed:
        data = np.concatenate([data, data[:1]])
    s = np.concatenate([[0.0], np.cumsum(
        np.linalg.norm(np.diff(data[:, :3], axis=0), axis=1))])
    n = max(3, int(round(s[-1] / spacing)))
    x = np.linspace(0.0, s[-1], n + 1)
    if closed:
        x = x[:-1]
    return np.stack([np.interp(x, s, c) for c in data.T], 1)


class Pen:
    """Draws a road piece by piece, with exact radii and on any surface:

        pen = Pen((0, 0, 0), h=90)
        pen.forward(60); pen.turn(90, 25); pen.pitch(90, 20); path = pen.path()
    """

    def __init__(self, position=(0, 0, 0), h=0.0, step=1.0, up=Y, forward=None):
        a = math.radians(h)
        f = (math.sin(a), 0.0, math.cos(a)) if forward is None else forward
        self.m = basis(f, up)
        self.position = np.asarray(position, float)
        self.step = step
        self.points, self.ups = [self.position.copy()], [self.m[:, 1].copy()]

    def _go(self, length, axis=None, angle=0.0, climb=0.0):
        """axis: 0 pitch, 1 turn, 2 roll. angle in degrees over the length."""
        n = max(1, int(round(length / self.step)))
        a = math.radians(angle) / n
        c, s = math.cos(a), math.sin(a)
        half = math.cos(a / 2), math.sin(a / 2)
        chord = length / n
        if axis in (0, 1) and abs(a) > 1e-9:
            chord *= math.sin(a / 2) / (a / 2)
        for _ in range(n):
            r, u, f = self.m.T
            if axis == 1:
                way = f * half[0] + r * half[1]
                f, r = f * c + r * s, r * c - f * s
            elif axis == 0:
                way = f * half[0] + u * half[1]
                f, u = f * c + u * s, u * c - f * s
            else:
                way = f
                if axis == 2:
                    u, r = u * c + r * s, r * c - u * s
            self.position = self.position + way * chord + u * (climb / n)
            self.m = np.column_stack([r, u, f])
            self.points.append(self.position.copy())
            self.ups.append(u.copy())
        return self

    def forward(self, length, climb=0.0):
        return self._go(length, climb=climb)

    def turn(self, angle, radius, climb=0.0):
        """angle > 0 to the right. climb: metres up over the whole piece."""
        return self._go(abs(math.radians(angle)) * radius, 1, angle, climb)

    def pitch(self, angle, radius):
        """angle > 0 up: from the floor to the wall in front."""
        return self._go(abs(math.radians(angle)) * radius, 0, angle)

    def roll(self, angle, length):
        """angle > 0: the right edge goes down. The road turns on its axis."""
        return self._go(length, 2, angle)

    def path(self, closed=False, spacing=2.0, smooth=0.0, width=12.0, bank=0.0):
        points, ups = self.points, self.ups
        if closed and np.linalg.norm(points[0] - points[-1]) < self.step * 1.5:
            points, ups = points[:-1], ups[:-1]
        return Path3.through(points, closed, spacing, smooth, width, bank, ups,
                             curve=False)


# --------------------------------------------------------------------------- #
# Meshes
# --------------------------------------------------------------------------- #
class Mesh:
    """Triangles with one material. Parts are added one after the other."""

    def __init__(self, material=""):
        self.material = material
        self._parts = []

    def add(self, p, n, uv, tri, color=None):
        p = np.asarray(p, float).reshape(-1, 3)
        n = np.broadcast_to(np.asarray(n, float), p.shape)
        uv = np.broadcast_to(np.asarray(uv, float), (len(p), 2))
        c = np.ones((len(p), 3)) if color is None else \
            np.broadcast_to(np.asarray(color, float), (len(p), 3))
        self._parts.append((p, n, uv, np.asarray(tri, int).reshape(-1, 3), c))
        return self

    def join(self, *meshes):
        for m in meshes:
            self._parts += m._parts
        return self

    @property
    def data(self):
        """p, n, uv, triangles, colours as single arrays."""
        if not self._parts:
            z = np.zeros((0, 3))
            return z, z, np.zeros((0, 2)), np.zeros((0, 3), int), z
        if len(self._parts) > 1:
            start = np.cumsum([0] + [len(x[0]) for x in self._parts[:-1]])
            columns = list(zip(*self._parts))
            columns[3] = [t + s for t, s in zip(columns[3], start)]
            self._parts = [tuple(np.concatenate(c) for c in columns)]
        return self._parts[0]

    @property
    def triangles(self):
        return sum(len(x[3]) for x in self._parts)

    def moved(self, m):
        """A copy, placed with a 4x4 matrix."""
        p, n, uv, tri, c = self.data
        r = m[:3, :3]
        out = Mesh(self.material)
        flip = np.linalg.det(r) < 0
        return out.add(p @ r.T + m[:3, 3], unit(n @ np.linalg.inv(r)), uv,
                       tri[:, ::-1] if flip else tri, c)

    def tinted(self, color):
        p, n, uv, tri, c = self.data
        return Mesh(self.material).add(p, n, uv, tri, c * np.asarray(color, float))

    def flipped(self):
        p, n, uv, tri, c = self.data
        return Mesh(self.material).add(p, -n, uv, tri[:, ::-1], c)

    def two_sided(self):
        """With a second face at the back, for glass, signs and flags."""
        return Mesh(self.material).join(self, self.flipped())

    def using(self, material):
        return Mesh(material).join(self)

    def bounds(self):
        p = self.data[0]
        return p.min(0), p.max(0)

    # ---- simple faces ----
    def quad(self, a, b, c, d, uv=((0, 0), (1, 0), (1, 1), (0, 1)), cuts=(1, 1),
             color=None):
        """Seen from the front, a is the top left corner, b top right, c bottom
        right, d bottom left. cuts: subdivisions, since the relativistic effects
        move only vertices."""
        a, b, c, d = (np.asarray(x, float) for x in (a, b, c, d))
        nu, nv = cuts
        u, v = np.meshgrid(np.linspace(0, 1, nu + 1), np.linspace(0, 1, nv + 1))
        blend = lambda w: ((1 - u) * (1 - v))[..., None] * w[0] + \
            (u * (1 - v))[..., None] * w[1] + (u * v)[..., None] * w[2] + \
            ((1 - u) * v)[..., None] * w[3]
        p = blend((a, b, c, d)).reshape(-1, 3)
        t = blend(np.asarray(uv, float)).reshape(-1, 2)
        n = unit(np.cross(b - a, d - a) + np.cross(d - c, b - c))
        i = (np.arange(nv)[:, None] * (nu + 1) + np.arange(nu)).ravel()
        k = nu + 1
        tri = np.stack([i, i + 1, i + k + 1, i, i + k + 1, i + k], 1)
        return self.add(p, n, t, tri, color)


def box(size, center=(0, 0, 0), material="", tile=None, faces="all", uv=None,
        max_edge=0.0):
    """Box with the lengths size = (x, y, z); center is the middle of its bottom.
    tile: metres per picture, None stretches one picture over each side.
    faces: letters of the sides to make, of l r t d f b (d: down)."""
    x, y, z = np.asarray(size, float)
    c = np.asarray(center, float)
    m = Mesh(material)
    X, H, Z = np.array([x / 2, 0, 0]), np.array([0, y, 0]), np.array([0, 0, z / 2])
    sides = {   # top left, top right, bottom right, bottom left, width, height
        "b": (H - X - Z, H + X - Z, X - Z, -X - Z, x, y),
        "f": (H + X + Z, H - X + Z, Z - X, X + Z, x, y),
        "l": (H - X + Z, H - X - Z, -X - Z, Z - X, z, y),
        "r": (H + X - Z, H + X + Z, X + Z, X - Z, z, y),
        "t": (H - X + Z, H + X + Z, H + X - Z, H - X - Z, x, z),
        "d": (-X - Z, X - Z, X + Z, Z - X, x, z)}
    for name, (p0, p1, p2, p3, w, h) in sides.items():
        if faces != "all" and name not in faces:
            continue
        a, b = (w / tile, h / tile) if tile else (1.0, 1.0)
        t = uv or ((0, 0), (a, 0), (a, b), (0, b))
        cuts = (max(1, math.ceil(w / max_edge)), max(1, math.ceil(h / max_edge))) \
            if max_edge else (1, 1)
        m.quad(c + p0, c + p1, c + p2, c + p3, t, cuts)
    return m


def panel(width, height, material="", uv=((0, 0), (1, 0), (1, 1), (0, 1)),
          cuts=None):
    """Upright picture in the plane z = 0, its bottom centre at the origin. It is
    read by somebody who looks along +z, i.e. by drivers if it is placed with
    path.matrix(s)."""
    w = width / 2
    cuts = cuts or (max(1, math.ceil(width / 3)), max(1, math.ceil(height / 3)))
    return Mesh(material).quad((-w, height, 0), (w, height, 0), (w, 0, 0),
                               (-w, 0, 0), uv, cuts)


def lathe(profile, material="", segments=16, u=1.0, v=1.0, smooth=True):
    """Turns points (radius, height) around the y axis. From the bottom to the
    top the outside is visible, from the top to the bottom the inside."""
    q = np.asarray(profile, float)
    m = Mesh(material)
    a = np.linspace(0, 2 * math.pi, segments + 1)
    ring = np.stack([np.sin(a), np.zeros_like(a), np.cos(a)], 1)
    d = np.diff(q, axis=0)
    flat = unit(np.stack([d[:, 1], -d[:, 0]], 1), (1.0, 0.0))
    s = np.concatenate([[0], np.cumsum(np.linalg.norm(d, axis=1))])
    s = s / max(s[-1], 1e-9)
    for j in range(len(q) - 1):
        n0 = n1 = flat[j]
        if smooth:
            if j > 0 and dot(flat[j], flat[j - 1]) > 0.7:
                n0 = unit(flat[j] + flat[j - 1], flat[j])
            if j + 1 < len(flat) and dot(flat[j], flat[j + 1]) > 0.7:
                n1 = unit(flat[j] + flat[j + 1], flat[j])
        p = np.concatenate([ring * q[k, 0] + Y * q[k, 1] for k in (j, j + 1)])
        n = np.concatenate([ring * w[0] + Y * w[1] for w in (n0, n1)])
        t = np.concatenate([np.stack([-a / (2 * math.pi) * u,
                                      np.full(len(a), (1 - s[k]) * v)], 1)
                            for k in (j, j + 1)])
        i, k = np.arange(segments), segments + 1
        tri = np.stack([i, i + 1, i + k + 1, i, i + k + 1, i + k], 1)
        if q[j, 0] < 1e-6:
            tri = tri[:, 3:]
        elif q[j + 1, 0] < 1e-6:
            tri = tri[:, [0, 1, 5]]
        m.add(p, n, t, tri)
    return m


def cylinder(radius, height, material="", segments=16, top=None, tile=None):
    """Also a cone, with another radius at the top. Stands on the origin."""
    top = radius if top is None else top
    u = max(1, round(2 * math.pi * radius / tile)) if tile else 1
    m = lathe([(radius, 0), (top, height)], material, segments, u,
              height / tile if tile else 1)
    if top > 0:
        m.join(lathe([(top, height), (0, height)], material, segments))
    return m


def sphere(radius, material="", segments=24, rings=12, inside=False, top=90,
           bottom=-90):
    """Around the origin. With inside=True a sky dome."""
    a = np.radians(np.linspace(bottom, top, rings + 1))
    q = np.stack([np.cos(a) * radius, np.sin(a) * radius], 1)
    q[np.abs(q) < 1e-9] = 0.0
    m = lathe(q, material, segments)
    return m.flipped() if inside else m


def torus(radius, thickness, material="", segments=32, sides=10, u=1.0):
    """Ring in the plane z = 0 around the origin, e.g. to drive through."""
    a = np.linspace(0, 2 * math.pi, segments + 1)[:-1]
    path = Path3(np.stack([np.sin(a), np.cos(a), 0 * a], 1) * radius, True,
                 up=[0.0, 0.0, 1.0])
    return tube(path, thickness, material, sides, v=2 * math.pi * radius / u)


def extrude(outline, depth, material="", tile=1.0):
    """A plate with any outline of points (x, y), from z = -depth/2 to depth/2.
    Its front looks to -z, i.e. to a driver if it is placed with path.matrix."""
    q = np.asarray(outline, float)
    if _area(q) < 0:
        q = q[::-1]
    m, n, z = Mesh(material), len(q), depth / 2
    tri = triangulate(q)
    p = np.concatenate([q, np.zeros((n, 1))], 1)
    uv = np.stack([q[:, 0], -q[:, 1]], 1) / tile
    # Counterclockwise with x to the right means that the front looks to +z
    m.add(p + [0, 0, z], [0, 0, 1], uv * [-1, 1], tri)
    m.add(p - [0, 0, z], [0, 0, -1], uv, tri[:, ::-1])
    s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(
        np.concatenate([q, q[:1]]), axis=0), axis=1))]) / tile
    for i in range(n):
        a, b = p[i], p[(i + 1) % n]
        d = np.array([0, 0, z])
        m.quad(a + d, a - d, b - d, b + d,
               ((s[i], 0), (s[i], depth / tile), (s[i + 1], depth / tile), (s[i + 1], 0)))
    return m


def _area(q):
    x, y = q[:, 0], q[:, 1]
    return 0.5 * float(np.sum(x * np.roll(y, -1) - np.roll(x, -1) * y))


def triangulate(q):
    """Cuts a simple polygon (counterclockwise) into triangles."""
    q = np.asarray(q, float)
    left, out = list(range(len(q))), []
    cross = lambda a, b, c: (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    while len(left) > 3:
        for k in range(len(left)):
            i, j, l = left[k - 1], left[k], left[(k + 1) % len(left)]
            a, b, c = q[i], q[j], q[l]
            if cross(a, b, c) <= 1e-12:
                continue
            if any(cross(a, b, q[m]) >= -1e-12 and cross(b, c, q[m]) >= -1e-12 and
                   cross(c, a, q[m]) >= -1e-12
                   for m in left if m not in (i, j, l)):
                continue
            out.append((i, j, l))
            del left[k]
            break
        else:           # only points on one line are left, or it crosses itself
            left.pop()
    out.append(tuple(left))
    return np.array(out, int)


# Profiles are lists of points (k, x, y): k * half the width of the road + x to
# the right, and y above it. A face is seen from the left hand of somebody who
# walks along the profile, looking in driving direction with the road below.
def across(cuts=4, lift=0.0):
    """The surface of the road."""
    return [(k, 0.0, lift) for k in np.linspace(-1, 1, cuts + 1)]


def wall_profile(side, height=1.0, thick=0.4, foot=0.4, gap=0.0):
    """Wall at the left (side=-1) or right (1) edge, without its bottom. foot:
    how far it goes below the road, gap: distance from the edge."""
    q = [(1, gap, -foot), (1, gap, height), (1, gap + thick, height),
         (1, gap + thick, -foot)]
    return q if side > 0 else [(-1, -x, y) for _, x, y in q[::-1]]


def kerb_profile(side, width=0.8, height=0.06):
    q = [(1, 0.0, 0.01), (1, width * 0.5, height), (1, width, 0.0)]
    return q if side > 0 else [(-1, -x, y) for _, x, y in q[::-1]]


def verge_profile(side, width=6.0, drop=0.0, inner=0.0):
    """Strip beside the road, e.g. grass."""
    q = [(1, inner, 0.0), (1, inner + width, -drop)]
    return q if side > 0 else [(-1, -x, y) for _, x, y in q[::-1]]


def tunnel_profile(height=6.0, gap=0.5, segments=12, wall=1.5):
    """The inside of a tunnel: walls with an arch above them."""
    a = np.linspace(0, math.pi, segments + 1)
    q = [(1.0, gap, -0.3)]
    q += [(math.cos(x), gap * math.cos(x), wall + math.sin(x) * (height - wall))
          for x in a]
    return q + [(-1.0, -gap, -0.3)]


def circle_profile(radius, segments=10, lateral=0.0, height=0.0):
    a = np.linspace(0, 2 * math.pi, segments + 1)
    return [(0, lateral + radius * math.sin(x), height + radius * math.cos(x))
            for x in a]


def sweep(path, profile, material="", u=None, v=8.0, smooth=40.0, mask=None,
          caps=False, u_range=(0.0, 1.0), color=None, planar=0.0):
    """Moves a profile along a road.

    profile: points (k, x, y), see above; each value can be an array with one
        value per sample. mask: one bool per interval, see Path3.clear_of.
    u: metres per picture across the road, None fits u_range to the profile.
    v: metres per picture along the road. smooth: edges of the profile that are
        less sharp (degrees) look round. caps: closes the ends of open pieces.
    planar: picture coordinates from x and z instead, in metres per picture, for
        squares and ground that several pieces share.
    """
    n, closed = len(path), path.closed
    column = lambda x: np.broadcast_to(np.asarray(x, float), (n,))
    points = np.stack([path.offset(column(k) * path.half + column(x), column(y))
                       for k, x, y in profile], 1)                  # n, m, 3
    m = points.shape[1]
    d = np.diff(points, axis=1)
    size = np.linalg.norm(d, axis=2)
    if closed:
        along = np.roll(points, -1, 0) - np.roll(points, 1, 0)
    else:
        along = np.gradient(points, axis=0)
    flat = unit(np.cross((along[:, :-1] + along[:, 1:]) * 0.5, d), (0, 1, 0))
    cos = math.cos(math.radians(smooth))
    ring = np.linalg.norm(points[:, 0] - points[:, -1], axis=1).max() < 1e-6
    # Picture coordinates
    if u is None:
        total = np.concatenate([[0], np.cumsum(size.mean(0))])
        us = u_range[0] + total / max(total[-1], 1e-9) * (u_range[1] - u_range[0])
    else:
        us = np.concatenate([[0], np.cumsum(size.mean(0))]) / u
        us = us - round(us[-1] / 2)
    tiles = path.length / v
    if closed:
        tiles = max(1, round(tiles))
    vs = np.append(path.s, path.length) / path.length * tiles if closed else \
        path.s / path.length * tiles
    count = n if closed else n - 1
    mask = np.ones(count, bool) if mask is None else np.asarray(mask, bool)
    out = Mesh(material)
    # Pieces: at gaps, and every 4 pictures, because v is stored with 11 bits
    starts, i = [], 0
    while i < count:
        if not mask[i]:
            i += 1
            continue
        j = i + 1
        while j < count and mask[j] and vs[j + 1] - math.floor(vs[i]) <= 4.0:
            j += 1
        starts.append((i, j))
        i = j
    wide = [np.linalg.norm(points[:, j + 1] - points[:, j], axis=1).max() > 1e-6
            for j in range(m - 1)]
    for a, b in starts:
        row = np.arange(a, b + 1)
        at = row % n
        shift = math.floor(vs[a]) + 2
        for j in range(m - 1):
            if not wide[j]:
                continue
            n0 = n1 = flat[at, j]
            before = j - 1 if j > 0 else (m - 2 if ring else None)
            after = j + 1 if j + 1 < m - 1 else (0 if ring else None)
            if before is not None:
                near = dot(flat[at, j], flat[at, before]) > cos
                n0 = np.where(near[:, None], unit(flat[at, j] + flat[at, before]), n0)
            if after is not None:
                near = dot(flat[at, j], flat[at, after]) > cos
                n1 = np.where(near[:, None], unit(flat[at, j] + flat[at, after]), n1)
            p = np.concatenate([points[at, j], points[at, j + 1]])
            if planar:
                t = p[:, [0, 2]] / planar
                t = t - np.round(t.mean(0))
            else:
                t = np.concatenate([np.stack([np.full(len(row), us[k]),
                                              vs[row] - shift], 1) for k in (j, j + 1)])
            # Pictures point forwards with their top
            t = t * [1, -1]
            q, k = np.arange(b - a), b - a + 1
            tri = np.stack([q, q + 1, q + k + 1, q, q + k + 1, q + k], 1)
            out.add(p, np.concatenate([n0, n1]), t, tri, color)
        if caps:
            first = a == 0 and not closed or a > 0 and not mask[a - 1] or \
                closed and a == 0 and not mask[-1]
            last = b == count and not closed or b < count and not mask[b] or \
                closed and b == count and not mask[0]
            flat2d = np.stack([dot(points[at[0]] - path.p[at[0]], path.side[at[0]]),
                               dot(points[at[0]] - path.p[at[0]], path.up[at[0]])], 1)
            order = np.arange(m - 1 if ring else m)
            if _area(flat2d[order]) < 0:
                order = order[::-1]
            tri = order[triangulate(flat2d[order])]
            uv = flat2d * [1, -1] / (u or max(np.ptp(flat2d, 0).max(), 1e-6))
            if first:
                out.add(points[at[0]], -path.t[at[0]], uv, tri[:, ::-1], color)
            if last:
                out.add(points[at[-1]], path.t[at[-1]], uv, tri, color)
    k = np.abs(path.curvature())
    reach = max(np.abs(column(a) * path.half + column(x)).max() for a, x, _ in profile)
    if reach * k.max() > 1.0:
        s = path.s[int(np.argmax(k))]
        print(f"[trackkit] {material}: {reach:.1f} m from the middle, but the radius "
              f"is only {1 / k.max():.1f} m at metre {s:.0f}, so it can fold there")
    return out


def tube(path, radius, material="", sides=10, v=4.0, u=None, caps=False):
    """Pipe or cable along a line."""
    return sweep(path, circle_profile(radius, sides), material, u, v, 180.0, caps=caps)


def rail(path, side, height=0.8, gap=0.3, material="", every=4.0, thick=0.12,
         mask=None):
    """Guard rail with posts."""
    x = side * gap
    bar = [(side, x + a, b) for a, b in ((-thick / 2, height - 0.3), (-thick / 2, height),
           (thick / 2, height), (thick / 2, height - 0.3), (-thick / 2, height - 0.3))]
    m = sweep(path, bar, material, v=4.0, smooth=1, mask=mask)
    post = box((thick, height, thick), (0, -0.2, 0), material, faces="lrfbt")
    for s in np.arange(0, path.length, every):
        i = min(int(s / path.spacing), len(path) - 2)
        if mask is None or mask[i]:
            m.join(post.moved(path.matrix(s, side * path.half[i] + x + side * thick)))
    return m


def copies(mesh, places, colors=None):
    """One mesh with a copy at each place (4x4 matrices of matrix, turned or
    path.matrix). For more than about 50 copies this is faster than objects."""
    out = Mesh(mesh.material)
    p, n, uv, tri, c = mesh.data
    for i, m in enumerate(places):
        r = m[:3, :3]
        color = c if colors is None else c * np.asarray(colors[i], float)
        out.add(p @ r.T + m[:3, 3], unit(n @ np.linalg.inv(r)), uv, tri, color)
    return out


def ground(size, center=(0, 0, 0), material="", cells=24, tile=8.0, height=None):
    """Level square, or hills with height(x, z) for arrays of coordinates."""
    x = np.linspace(-size / 2, size / 2, cells + 1)
    gx, gz = np.meshgrid(x + center[0], x + center[2])
    h = lambda a, b: np.full(a.shape, float(center[1])) if height is None else \
        np.asarray(height(a, b), float)
    gy, e = h(gx, gz), 0.5
    n = unit(np.stack([h(gx - e, gz) - h(gx + e, gz), np.full(gx.shape, 2 * e),
                       h(gx, gz - e) - h(gx, gz + e)], -1))
    m, k = Mesh(material), cells + 1
    step = max(1, int(4 * tile / (size / cells)))     # see sweep: short pictures
    for a in range(0, cells, step):
        for b in range(0, cells, step):
            part = np.s_[a:min(a + step, cells) + 1, b:min(b + step, cells) + 1]
            p = np.stack([gx, gy, gz], -1)[part]
            rows, k = p.shape[:2]
            uv = p.reshape(-1, 3)[:, [0, 2]] / tile * [1, -1]
            i = (np.arange(rows - 1)[:, None] * k + np.arange(k - 1)).ravel()
            tri = np.stack([i, i + k, i + k + 1, i, i + k + 1, i + 1], 1)
            m.add(p, n[part].reshape(-1, 3), uv - np.round(uv.mean(0)), tri)
    return m


def chunks(mesh, size=100.0):
    """Cuts a mesh into cubes, so that what is behind the camera isn't drawn and
    no piece has too many vertices."""
    p, n, uv, tri, c = mesh.data
    if not len(tri):
        return []
    cell = np.floor(p[tri].mean(1) / size).astype(int) if size else np.zeros((len(tri), 3), int)
    _, group = np.unique(cell, axis=0, return_inverse=True)
    out = []
    order = np.argsort(group.ravel(), kind="stable")
    for part in np.split(order, np.flatnonzero(np.diff(group.ravel()[order])) + 1):
        while len(part):
            t = tri[part]
            fresh = np.zeros(len(p), bool)
            fresh[t.ravel()] = True
            if fresh.sum() > MAX_VERTICES:
                t = t[:MAX_VERTICES // 3]
                fresh[:] = False
                fresh[t.ravel()] = True
            new = np.cumsum(fresh) - 1
            out.append(Mesh(mesh.material).add(p[fresh], n[fresh], uv[fresh],
                                               new[t], c[fresh]))
            part = part[len(t):]
    return out


def tangents(p, n, uv, tri):
    """Direction of u for normal maps, and the sign of the other direction."""
    e1, e2 = p[tri[:, 1]] - p[tri[:, 0]], p[tri[:, 2]] - p[tri[:, 0]]
    d1, d2 = uv[tri[:, 1]] - uv[tri[:, 0]], uv[tri[:, 2]] - uv[tri[:, 0]]
    det = d1[:, 0] * d2[:, 1] - d2[:, 0] * d1[:, 1]
    r = np.where(np.abs(det) > 1e-12, 1 / np.where(det == 0, 1, det), 0)[:, None]
    tu = (e1 * d2[:, 1:] - e2 * d1[:, 1:]) * r
    tv = (e2 * d1[:, :1] - e1 * d2[:, :1]) * r
    t, b = np.zeros_like(p), np.zeros_like(p)
    for k in range(3):
        np.add.at(t, tri[:, k], tu)
        np.add.at(b, tri[:, k], tv)
    t = unit(t - n * dot(t, n)[:, None], (1.0, 0.0, 0.0))
    # The green channel points to the top of the picture, where v is 0
    return t, np.where(dot(np.cross(n, t), -b) < 0, -1, 1)


def _pack(n, w=None):
    n = np.clip(n, -1.0, 1.0)
    v = np.where(n > 0, np.floor(n * 511 + 0.5), np.ceil(n * 512 - 0.5)).astype(np.int64) & 1023
    out = v[:, 0] | v[:, 1] << 10 | v[:, 2] << 20
    if w is not None:
        out |= np.where(w > 0, 1, 3) << 30
    return out.astype("<u4")


def write_spm(path, meshes, textures=None):
    """Writes a mesh, or several with different textures as one file. textures:
    file name of each material, by default the material is the file name."""
    meshes = [meshes] if isinstance(meshes, Mesh) else list(meshes)
    names = [(textures or {}).get(m.material, m.material) for m in meshes]
    if any("." not in x for x in names):
        raise ValueError(f"{path}: unknown material in {names}")
    data = [m.data for m in meshes]
    colors = any((d[4] != 1.0).any() for d in data)
    fields = [("p", "<3f4"), ("n", "<u4")] + ([("c", "u1", 4)] if colors else []) + \
        [("uv", "<2f2"), ("t", "<u4")]
    corners = np.concatenate([d[0] for d in data])
    if not np.isfinite(corners).all():
        raise ValueError(f"{path}: position is not a number")
    with open(path, "wb") as f:
        # Version 1, without bones. Bits: 1 normals, 2 colours, 4 tangents
        f.write(b"SP\x0a" + bytes([1 | 2 * colors | 4]))
        f.write(struct.pack("<6f", *corners.min(0), *corners.max(0)))
        f.write(struct.pack("<H", len(names)))
        for name in names:
            raw = name.encode("utf-8")
            f.write(struct.pack("<B", len(raw)) + raw + b"\0")
        f.write(struct.pack("<HH", 1, len(meshes)))
        for k, (p, n, uv, tri, c) in enumerate(data):
            if len(p) > 65535 or not len(tri):
                raise ValueError(f"{path}: {len(p)} vertices, {len(tri)} triangles")
            n = unit(n)
            v = np.zeros(len(p), fields)
            v["p"], v["n"], v["uv"] = p, _pack(n), uv
            v["t"] = _pack(*tangents(p, n, uv, tri))
            if colors:
                v["c"][:, 1:] = np.clip(c * 255 + 0.5, 0, 255)
            f.write(struct.pack("<IIH", len(p), tri.size, k))
            f.write(v.tobytes())
            f.write(tri.astype("<u2" if len(p) > 255 else "u1").tobytes())


def read_spm(path):
    """List of (texture, positions, normals, uv, triangles) of a static mesh."""
    b = Path(path).read_bytes()
    if b[:2] != b"SP" or b[2] >> 3 != 1:
        raise ValueError(f"{path}: not an SPM file")
    kind, flags = b[2] & 7, b[3]
    at = 28
    count, = struct.unpack_from("<H", b, at)
    at += 2
    textures = []
    for _ in range(count):
        pair = []
        for _ in range(2):
            pair.append(b[at + 1:at + 1 + b[at]].decode("utf-8"))
            at += 1 + b[at]
        textures.append(pair)
    sectors, = struct.unpack_from("<H", b, at)
    at += 2
    out = []
    for _ in range(sectors):
        buffers, = struct.unpack_from("<H", b, at)
        at += 2
        for _ in range(buffers):
            nv, ni, k = struct.unpack_from("<IIH", b, at)
            at += 10
            fields = [("p", "<3f4")]
            if flags & 1:
                fields.append(("n", "<u4"))
            tail = [("uv", "<2f2")] * bool(textures[k][0])
            tail += [("uv2", "<2f2")] * bool(tail and textures[k][1])
            tail += [("t", "<u4")] * bool(tail and flags & 4)
            tail += [("j", "<4i2"), ("w", "<4f2")] * (kind == 1)
            if flags & 2:       # white is one byte, other colours are four
                head = np.dtype(fields).itemsize
                rest = np.dtype(tail).itemsize if tail else 0
                full = np.dtype(fields + [("c", "u1", 4)] + tail)
                if all(b[at + i * full.itemsize + head] != 128 for i in range(nv)):
                    fields.append(("c", "u1", 4))
                else:
                    raw = bytearray()
                    p = at
                    for _ in range(nv):
                        c = 1 if b[p + head] == 128 else 4
                        raw += b[p:p + head] + b[p + head + c:p + head + c + rest]
                        p += head + c + rest
                    v = np.frombuffer(bytes(raw), np.dtype(fields + tail))
                    at = p
                    tail = None
            if tail is not None:
                kinds = np.dtype(fields + tail)
                v = np.frombuffer(b, kinds, nv, at)
                at += nv * kinds.itemsize
            index = "<u2" if nv > 255 else "u1"
            tri = np.frombuffer(b, index, ni, at).astype(int).reshape(-1, 3)
            at += ni * np.dtype(index).itemsize
            n = np.tile(Y, (nv, 1))
            if flags & 1:
                raw = v["n"].astype(np.int64)
                n = np.stack([(raw >> k2) & 1023 for k2 in (0, 10, 20)], 1)
                n = unit(np.where(n > 511, n - 1024, n))
            uv = v["uv"].astype(float) if "uv" in v.dtype.names else np.zeros((nv, 2))
            out.append((textures[k][0], v["p"].astype(float), n, uv, tri))
    return out


# --------------------------------------------------------------------------- #
# Pictures: arrays [height, width, 1 to 4], 0 to 1 or uint8, row 0 at the top
# --------------------------------------------------------------------------- #
def _bytes(image):
    image = np.asarray(image)
    if image.ndim == 2:
        image = image[..., None]
    if image.dtype != np.uint8:
        image = (np.clip(image, 0.0, 1.0) * 255 + 0.5).astype(np.uint8)
    if image.shape[2] == 1:
        image = np.repeat(image, 3, 2)
    return image


def write_png(path, image):
    image = _bytes(image)
    h, w, c = image.shape
    try:
        from PIL import Image
        Image.fromarray(image).save(path, optimize=True)
        return
    except ImportError:
        pass
    up = image.copy()
    up[1:] -= image[:-1]        # filter 2: difference to the row above
    rows = np.concatenate([np.full((h, 1), 2, np.uint8), up.reshape(h, -1)], 1)
    chunk = lambda tag, d: struct.pack(">I", len(d)) + tag + d + \
        struct.pack(">I", zlib.crc32(tag + d))
    Path(path).write_bytes(
        b"\x89PNG\r\n\x1a\n" +
        chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, {3: 2, 4: 6}[c], 0, 0, 0)) +
        chunk(b"IDAT", zlib.compress(rows.tobytes(), 9)) + chunk(b"IEND", b""))


def write_picture(path, image, quality=90):
    """PNG or JPEG, by the ending. JPEG has no alpha."""
    if str(path).lower().endswith((".jpg", ".jpeg")):
        from PIL import Image
        Image.fromarray(_bytes(image)[..., :3]).save(path, quality=quality, optimize=True)
    else:
        write_png(path, image)


def solid(color, size=8):
    return np.broadcast_to(np.asarray(color, float), (size, size, len(color))).copy()


def grid(width, height=None):
    """u and v of the middle of every pixel."""
    height = height or width
    return np.meshgrid((np.arange(width) + 0.5) / width, (np.arange(height) + 0.5) / height)


def blend(a, b, t):
    """From colour or picture a to b, t is a picture without colour."""
    t = np.asarray(t, float)[..., None]
    return np.asarray(a, float) * (1 - t) + np.asarray(b, float) * t


def noise(size, cells=4, octaves=5, seed=1, height=None):
    """Clouds from 0 to 1 that can be repeated in both directions."""
    w, h = size, height or size
    rng = np.random.default_rng(seed)
    u, v = grid(w, h)
    out, weight, total = np.zeros((h, w)), 1.0, 0.0
    for _ in range(octaves):
        if cells * 2 > max(w, h):
            break
        table = rng.random((cells, cells))
        x, y = u * cells, v * cells
        i, j = np.floor(x).astype(int), np.floor(y).astype(int)
        a, b = smoothstep(x - i), smoothstep(y - j)
        g = lambda di, dj: table[(j + dj) % cells, (i + di) % cells]
        out += weight * ((g(0, 0) * (1 - a) + g(1, 0) * a) * (1 - b) +
                         (g(0, 1) * (1 - a) + g(1, 1) * a) * b)
        total += weight
        cells, weight = cells * 2, weight * 0.5
    out /= total
    return (out - out.min()) / max(np.ptp(out), 1e-9)


def normal_map(height, strength=2.0):
    """Normal map from heights 0 to 1. strength: how many pixels high 1 is."""
    h = np.asarray(height, float) * strength
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5
    dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 0.5
    n = unit(np.stack([-dx, dy, np.ones_like(h)], -1))
    return n * 0.5 + 0.5


FONT_FILES = {"sans": ("Cantarell-Regular.otf", "wqy-microhei.ttf"),
              "title": ("SigmarOne.otf", "wqy-microhei.ttf"),
              "cjk": ("wqy-microhei.ttf",)}
_FONTS = {}


def _font(file, size):
    from PIL import ImageFont
    key = file, size
    if key not in _FONTS:
        _FONTS[key] = ImageFont.truetype(str(FONTS / file), size)
    return _FONTS[key]


def _has(file, char):
    """If a font contains a character: without it, it draws the same box as for
    one that can't exist."""
    key = "has", file, char
    if key not in _FONTS:
        font = _font(file, 32)
        look = lambda c: (font.getmask(c).size, bytes(font.getmask(c)))
        _FONTS[key] = char.isspace() or look(char) != look("\uffff")
    return _FONTS[key]


def text_mask(text, width, height, font="sans", fill=0.9, bold=0.0, vertical=False,
              align="center"):
    """Text as large as it fits, as a picture without colour. Several lines are
    separated with \\n. vertical: letters below each other, columns from right to
    left as in Japanese. Latin and CJK letters can be mixed; bold: line width
    added, as a share of the letter size."""
    from PIL import Image, ImageDraw
    files = FONT_FILES[font]
    size = 100
    pick = lambda c: next((f for f in files if _has(f, c)), None)
    missing = sorted({c for c in text if c != "\n" and not pick(c)})
    if missing:
        raise ValueError(f"no font for {missing}")
    lines = text.split("\n")
    stroke = int(size * bold)
    advance = lambda c: _font(pick(c), size).getlength(c) + stroke
    if vertical:
        w, h = len(lines) * size * 1.15, max(map(len, lines)) * size * 1.05
    else:
        w = max(sum(map(advance, l)) for l in lines)
        h = len(lines) * size * 1.2
    image = Image.new("L", (int(w + size), int(h + size)))
    draw = ImageDraw.Draw(image)
    for row, line in enumerate(lines):
        x = size / 2
        if align == "center" and not vertical:
            x += (w - sum(map(advance, line))) / 2
        for k, c in enumerate(line):
            f = _font(pick(c), size)
            if vertical:
                at = (size / 2 + (len(lines) - row - 0.5) * size * 1.15,
                      size / 2 + (k + 0.5) * size * 1.05)
                if c in "ー〜～—-…（）()「」[]":     # these are turned
                    letter = Image.new("L", (size * 2, size * 2))
                    ImageDraw.Draw(letter).text((size, size), c, 255, f, anchor="mm",
                                                stroke_width=stroke)
                    letter = letter.rotate(-90)
                    image.paste(255, (int(at[0]) - size, int(at[1]) - size), letter)
                else:
                    draw.text(at, c, 255, f, anchor="mm", stroke_width=stroke)
            else:
                # Letters of different fonts stand on the same line
                draw.text((x, size / 2 + (row + 0.85) * size * 1.2), c, 255, f,
                          anchor="ls", stroke_width=stroke)
                x += advance(c)
    area = image.getbbox()
    if not area:
        return np.zeros((height, width))
    image = image.crop(area)
    k = min(width * fill / image.width, height * fill / image.height)
    image = image.resize((max(1, round(image.width * k)), max(1, round(image.height * k))),
                         Image.LANCZOS)
    out = Image.new("L", (width, height))
    x = {"left": width * (1 - fill) / 2, "center": (width - image.width) / 2}[align]
    out.paste(image, (int(x), (height - image.height) // 2))
    return np.asarray(out, float) / 255


def text_picture(text, width, height, color=(1, 1, 1), back=(0, 0, 0), glow=0.0, **more):
    """Text in a colour on a background (colour or picture). glow: 0 to 1, light
    around the letters as of a neon sign."""
    mask = text_mask(text, width, height, **more)
    out = blend(np.asarray(back, float), color, mask) if np.ndim(back) == 1 else \
        blend(back, color, mask)
    if glow:
        soft = sum(gaussian(gaussian(mask, r, False).T, r, False).T
                   for r in (height * 0.02 + 0.5, height * 0.06 + 1)) * glow
        out = out + np.clip(soft, 0, 1)[..., None] * np.asarray(color, float) * (1 - mask[..., None])
    return np.clip(out, 0, 1)


# Which way the picture of each side of a sky box looks: (forwards, right, down)
_SKY = (("top", (0, 1, 0), None, None), ("bottom", (0, -1, 0), None, None),     # turned
        ("east", (1, 0, 0), (0, 0, -1), (0, -1, 0)), ("west", (-1, 0, 0), (0, 0, 1), (0, -1, 0)),
        ("south", (0, 0, -1), (-1, 0, 0), (0, -1, 0)), ("north", (0, 0, 1), (1, 0, 0), (0, -1, 0)))


def sky_pictures(color, size=512):
    """The 6 pictures of a sky box from color(directions), which gets an array
    [size, size, 3] of unit vectors and returns the colours."""
    out = {}
    a = (np.arange(size) + 0.5) / size * 2 - 1
    x, y = np.meshgrid(a, a)
    for name, f, right, down in _SKY:
        if right is None:
            # The engine turns these two: cube[r][c] = file[c][size - 1 - r]
            r, c = -x, y
            d = np.stack([c, np.full_like(c, f[1]), r * f[1]], -1)
        else:
            d = np.asarray(f, float) + x[..., None] * np.array(right) + y[..., None] * np.array(down)
        out[name] = np.clip(color(unit(d)), 0, 1)
    return out


# --------------------------------------------------------------------------- #
# GLB files, e.g. from Meshy
# --------------------------------------------------------------------------- #
def read_glb(path):
    """Mesh parts and pictures of a GLB file, in the coordinates of the game."""
    b = Path(path).read_bytes()
    if b[:4] != b"glTF":
        raise ValueError(f"{path}: not a GLB file")
    size = struct.unpack_from("<I", b, 12)[0]
    j = json.loads(b[20:20 + size])
    blob = b[28 + size:]
    if j.get("extensionsRequired"):
        raise ValueError(f"{path} needs {j['extensionsRequired']}; export it without")
    kinds = {5120: "i1", 5121: "u1", 5122: "<i2", 5123: "<u2", 5125: "<u4", 5126: "<f4"}
    widths = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}

    def view(i):
        v = j["bufferViews"][i]
        at = v.get("byteOffset", 0)
        return blob[at:at + v["byteLength"]], v.get("byteStride")

    def accessor(i):
        a = j["accessors"][i]
        raw, stride = view(a["bufferView"])
        kind, n = np.dtype(kinds[a["componentType"]]), widths[a["type"]]
        out = np.ndarray((a["count"], n), kind, raw, a.get("byteOffset", 0),
                         (stride or kind.itemsize * n, kind.itemsize))
        if a.get("normalized"):
            out = out / np.iinfo(kind).max
        return out

    def picture(slot):
        if not slot:
            return None
        from PIL import Image
        image = j["images"][j["textures"][slot["index"]]["source"]]
        return Image.open(io.BytesIO(view(image["bufferView"])[0])).convert("RGB")

    parts = []

    def node(i, m):
        k = j["nodes"][i]
        if "matrix" in k:
            local = np.array(k["matrix"], float).reshape(4, 4).T
        else:
            local = np.eye(4)
            x, y, z, w = k.get("rotation", (0, 0, 0, 1))
            local[:3, :3] = np.array([
                [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]
            ]) * np.array(k.get("scale", (1, 1, 1)), float)
            local[:3, 3] = k.get("translation", (0, 0, 0))
        m = m @ local
        for part in j["meshes"][k["mesh"]]["primitives"] if "mesh" in k else ():
            a = part["attributes"]
            p = accessor(a["POSITION"]).astype(float) @ m[:3, :3].T + m[:3, 3]
            tri = accessor(part["indices"]).astype(int).reshape(-1, 3) \
                if "indices" in part else np.arange(len(p)).reshape(-1, 3)
            if np.linalg.det(m[:3, :3]) < 0:
                tri = tri[:, ::-1]
            n = accessor(a["NORMAL"]).astype(float) @ np.linalg.inv(m[:3, :3]) \
                if "NORMAL" in a else _normals(p, tri)
            uv = accessor(a["TEXCOORD_0"]).astype(float) if "TEXCOORD_0" in a \
                else np.zeros((len(p), 2))
            # glTF is right-handed: x is mirrored, and so is the winding
            parts.append((p * [-1, 1, 1], unit(n) * [-1, 1, 1], uv, tri[:, ::-1],
                          part.get("material", 0)))
        for c in k.get("children", ()):
            node(c, m)

    for i in j["scenes"][j.get("scene", 0)]["nodes"]:
        node(i, np.eye(4))
    pictures = []
    for m in j.get("materials", [{}]):
        pbr = m.get("pbrMetallicRoughness", {})
        pictures.append({"color": picture(pbr.get("baseColorTexture")),
                         "factor": pbr.get("baseColorFactor", (1, 1, 1, 1)),
                         "rough": picture(pbr.get("metallicRoughnessTexture")),
                         "normal": picture(m.get("normalTexture")),
                         "emission": picture(m.get("emissiveTexture"))})
    return parts, pictures


def _normals(p, tri):
    n = np.zeros_like(p)
    face = np.cross(p[tri[:, 1]] - p[tri[:, 0]], p[tri[:, 2]] - p[tri[:, 0]])
    for k in range(3):
        np.add.at(n, tri[:, k], face)
    return unit(n)


_REDUCE = r'''
import bpy, sys, numpy as np
glb, out, ratio = sys.argv[-3], sys.argv[-2], float(sys.argv[-1])
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=glb)
objects = [o for o in bpy.data.objects if o.type == "MESH"]
bpy.ops.object.select_all(action="DESELECT")
for o in objects:
    o.select_set(True)
o = bpy.context.view_layer.objects.active = objects[0]
if len(objects) > 1:
    bpy.ops.object.join()
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
bpy.ops.object.mode_set(mode="EDIT")
bpy.ops.mesh.select_all(action="SELECT")
bpy.ops.mesh.remove_doubles(threshold=1e-6)     # GLB splits at the seams
bpy.ops.object.mode_set(mode="OBJECT")
faces = sum(len(p.vertices) - 2 for p in o.data.polygons)
m = o.modifiers.new("reduce", "DECIMATE")
m.ratio, m.use_collapse_triangulate = min(1.0, ratio / faces), True
bpy.ops.object.modifier_apply(modifier=m.name)
bpy.ops.object.shade_smooth_by_angle(angle=0.9)
d = o.data
d.calc_loop_triangles()
loops = np.array([t.loops for t in d.loop_triangles])
get = lambda things, name, n: np.array([getattr(x, name)[:] for x in things], float).reshape(-1, n)
p = get(d.vertices, "co", 3)[np.array([l.vertex_index for l in d.loops])]
n = get(d.corner_normals, "vector", 3)
uv = get(d.uv_layers.active.data, "uv", 2) if d.uv_layers else np.zeros((len(p), 2))
names = [x.name for x in d.materials]
material = np.array([t.material_index for t in d.loop_triangles])
with open(out, "wb") as f:
    np.savez(f, p=p, n=n, uv=uv, tri=loops, material=material, names=names)
open(out + ".done", "w").close()
'''


def find_blender():
    """$BLENDER, or Blender from the Microsoft Store, on the PATH, or the newest
    one in Program Files."""
    if os.environ.get("BLENDER"):
        return os.environ["BLENDER"]
    store = Path(os.environ.get("LOCALAPPDATA", "")) / "Microsoft/WindowsApps/blender-launcher.exe"
    if os.path.lexists(store):
        return str(store)
    if shutil.which("blender"):
        return shutil.which("blender")
    folder = Path(os.environ.get("ProgramFiles", "C:/Program Files")) / "Blender Foundation"
    installed = list(folder.glob("Blender */blender.exe"))
    if installed:
        # By number: 5.10 is newer than 5.9
        return str(max(installed, key=lambda p: [int(n) for n in re.findall(r"\d+", p.parent.name)]))
    raise RuntimeError("Blender not found: set BLENDER to the path of its program")


def run_blender(script, arguments, done, timeout=300):
    """Runs a script in a second Blender without a window or the user's settings.
    done: a file that the script writes at its end. Blender from the Microsoft
    Store can only be started with its launcher, which doesn't wait."""
    Path(done).unlink(missing_ok=True)
    subprocess.Popen([find_blender(),"--background", "--factory-startup", "--python", str(script),
                      "--", *map(str, arguments)], stdout=subprocess.DEVNULL,
                     stderr=subprocess.DEVNULL)
    end = time.time() + timeout
    while not Path(done).exists():
        if time.time() > end:
            raise RuntimeError(f"Blender didn't finish {script} in {timeout} s")
        time.sleep(0.3)


def glb_to_mesh(path, size=2.0, axis="max", polygons=None, turn=0.0, tilt=(0.0, 0.0),
                origin="ground", picture_size=512, material=""):
    """Mesh, picture and gloss map (see Track.material) of a GLB file.

    size: length in metres along axis (x, y, z or max for the longest).
    turn: degrees around y. The front of a glTF model is +z, the driving
    direction. tilt: degrees around x and z, before that.
    origin: "ground" (middle of the bottom), "center" or None (as in the file)
    polygons: more than that are reduced with Blender.
    """
    parts, pictures = read_glb(path)
    count = sum(len(x[3]) for x in parts)
    if polygons and count > polygons * 1.05:
        with tempfile.TemporaryDirectory() as folder:
            script, out = Path(folder) / "reduce.py", Path(folder) / "mesh.npz"
            script.write_text(_REDUCE, encoding="utf-8")
            run_blender(script, (Path(path).resolve(), out, polygons), f"{out}.done")
            with np.load(out) as d:
                p, n, uv, tri, which = (d[k] for k in ("p", "n", "uv", "tri", "material"))
        # Blender: x right, y back, z up, pictures from the bottom
        place = lambda v: np.stack([-v[:, 0], v[:, 2], -v[:, 1]], 1)
        p, n, uv = place(p), place(n), np.stack([uv[:, 0], 1 - uv[:, 1]], 1)
        parts = []
        for k in range(max(1, len(pictures))):
            t = tri[which == k]
            if len(t):          # corners with the same place and picture share a vertex
                key = np.concatenate([p, n, uv], 1)[t.ravel()].round(5)
                _, first, back = np.unique(key, axis=0, return_index=True, return_inverse=True)
                corner = t.ravel()[first]
                parts.append((p[corner], n[corner], uv[corner],
                              back.reshape(-1, 3)[:, ::-1], k))
    from PIL import Image
    used = sorted({x[4] for x in parts})
    side = math.ceil(math.sqrt(len(used)))
    tile = picture_size // side
    color = Image.new("RGB", (tile * side, tile * side))
    gloss = Image.new("RGB", color.size)
    for k, i in enumerate(used):
        m = pictures[i] if i < len(pictures) else {"factor": (1, 1, 1, 1)}
        at = (k % side * tile, k // side * tile)
        flat = tuple(int(max(0, min(1, c)) ** (1 / 2.2) * 255) for c in m["factor"][:3])
        image = m.get("color")
        color.paste(image.resize((tile, tile), Image.LANCZOS) if image else
                    Image.new("RGB", (tile, tile), flat), at)
        rough, light = m.get("rough"), m.get("emission")
        small = lambda x: np.asarray(x.resize((tile, tile), Image.LANCZOS), float) / 255
        g = np.zeros((tile, tile, 3))
        if rough:
            g[..., 0], g[..., 1] = 1 - small(rough)[..., 1], small(rough)[..., 2]
        if light:
            g[..., 2] = small(light).max(-1) * 0.5
        gloss.paste(Image.fromarray(_bytes(g)), at)
    mesh = Mesh(material)
    for p, n, uv, tri, i in parts:
        k = used.index(i)
        if side > 1:
            uv = (np.clip(uv, 0.002, 0.998) + [k % side, k // side]) / side
        mesh.add(p, n, uv, tri)
    a, b = np.radians(tilt)
    rx = np.array([[1, 0, 0], [0, math.cos(a), -math.sin(a)], [0, math.sin(a), math.cos(a)]])
    rz = np.array([[math.cos(b), -math.sin(b), 0], [math.sin(b), math.cos(b), 0], [0, 0, 1]])
    m = turned(h=turn)
    m[:3, :3] = m[:3, :3] @ rz @ rx
    mesh = mesh.moved(m)
    low, high = mesh.bounds()
    extent = high - low
    k = size / (extent.max() if axis == "max" else extent["xyz".index(axis)])
    middle = (low + high) / 2
    move = {"ground": -np.array([middle[0], low[1], middle[2]]), "center": -middle,
            None: np.zeros(3)}[origin]
    m = np.eye(4) * k
    m[:3, 3], m[3, 3] = move * k, 1
    return mesh.moved(m), np.asarray(color), np.asarray(gloss)


def glb_to_spm(path, folder, name, **options):
    """Writes name.spm and name.png. Returns the mesh."""
    folder = Path(folder)
    mesh, picture, _ = glb_to_mesh(path, material=f"{name}.png", **options)
    write_spm(folder / f"{name}.spm", chunks(mesh, 0))
    write_png(folder / f"{name}.png", picture)
    return mesh


# --------------------------------------------------------------------------- #
# The track folder
# --------------------------------------------------------------------------- #
class Track:
    """Collects everything and writes the folder, see the manual."""

    def __init__(self, ident, name, folder=None, **info):
        """info: attributes of track.xml, e.g. laps=2, music="...", designer="..."."""
        if ident != ident.lower():
            raise ValueError("names have to be lower case, for Linux")
        self.ident = ident
        self.name = name
        self.dir = Path(folder) if folder else TRACKS / ident
        self.info = info
        self.files = {}         # file name: function that writes it
        self.textures = {}      # material name: file name of its picture
        self.surfaces = {}      # the same for collision, so both can have a "road"
        self.materials = {}     # file name: line of materials.xml
        self.visual, self.solid, self.pads = [], [], []
        self.statics, self.scene, self.checks = [], [], []
        self.starts, self.items = [], []
        self.grid = None
        self.quads, self.graph = [], []
        self.main, self.branches = None, []
        self.heights = (-1.5, 4.5)
        self.space = (40.0, 10.0, 30.0)
        self.licenses = []
        self.lights = 0
        self._sun = {"xyz": "100 200 100", "sun-diffuse": "255 255 255",
                     "ambient": "120 120 130", "fog": "false"}
        self._sky = '<sky-color rgb="100 150 220"/>'
        self._far = 1000

    # ---- materials ----
    def material(self, name, picture, kind="solid", smooth=0.0, metal=0.0, glow=0.0,
                 normal=None, double=False, jpeg=False, clamp=False, **more):
        """A material that is only seen. picture: array or colour (r, g, b).

        kind: solid; glow (keeps its colour in the dark, no light or shadow on
            it); add (light: black is invisible); blend (alpha, e.g. glass);
            cut (alpha above 0.5, e.g. leaves and grates)
        smooth, metal, glow: 0 to 1, numbers or pictures without colour. glow
            lights up a solid material, 0.3 is as bright as in daylight.
        normal: normal map, see normal_map. double: seen from both sides.
        """
        file = f"{self.ident}_{name}.{'jpg' if jpeg else 'png'}"
        picture = np.asarray(picture, float) if not isinstance(picture, np.ndarray) else picture
        if picture.ndim == 1:
            picture = solid(picture)
        if kind == "cut" and picture.shape[-1] < 4 or kind == "blend" and picture.shape[-1] < 4:
            raise ValueError(f"{name}: {kind} needs a picture with alpha")
        shader = {"solid": "solid", "glow": "unlit", "add": "additive",
                  "blend": "alphablend", "cut": "alphatest"}[kind]
        a = {"name": file, "shader": shader, "ignore": "Y"}
        if normal is not None:
            a.pop("shader")
            a["normal-map"] = f"{self.ident}_{name}_n.png"
            self.files[a["normal-map"]] = lambda p, x=normal: write_png(p, x)
        if kind in ("solid", "cut") and any(np.any(x) for x in (smooth, metal, glow)):
            size = max([np.shape(x) for x in (smooth, metal, glow) if np.ndim(x)], default=(8, 8))
            g = np.stack([np.broadcast_to(np.asarray(x, float), size)
                          for x in (smooth, metal, glow)], -1)
            a["gloss-map"] = f"{self.ident}_{name}_g.png"
            self.files[a["gloss-map"]] = lambda p, x=g: write_png(p, x)
        if double:
            a["backface-culling"] = "N"
        if clamp:
            a["clampU"] = a["clampV"] = "Y"
        a.update({k.replace("_", "-"): v for k, v in more.items()})
        self.files[file] = lambda p, x=picture: write_picture(p, x)
        self.textures[name] = file
        self._material(a)
        return name

    def surface(self, name, gravity=False, inner="", **more):
        """A material of collision meshes. gravity: karts are pulled towards it,
        for banks of more than 25 degrees and for walls. more: attributes of the
        engine, e.g. max_speed=0.6, slowdown_time=1.5, reset="Y",
        collision_reaction="push". inner: child elements as text."""
        file = f"{self.ident}_c_{name}.png"
        a = {"name": file, "high-adhesion": "Y", "backface-culling": "N"}
        if gravity:
            a["has-gravity"] = "Y"
        a.update({k.replace("_", "-"): v for k, v in more.items()})
        self.files[file] = lambda p: write_png(p, solid((0.2, 0.2, 0.2)))
        self.surfaces[name] = file
        self._material(a, inner)
        return name

    def _material(self, a, inner=""):
        text = " ".join(f"{k}={quoteattr(str(v))}" for k, v in a.items())
        self.materials[a["name"]] = f"  <material {text}" + \
            (f">\n    {inner}\n  </material>" if inner else "/>")

    # ---- meshes ----
    def add(self, *meshes, chunk=100.0):
        """Scenery without collision. chunk: see chunks, 0 keeps it in one piece."""
        self.visual += [(m, chunk) for m in meshes if m.triangles]
        return self

    def collide(self, *meshes):
        """Invisible, for the wheels and bodies of karts. The surface with this
        name decides about grip and gravity."""
        self.solid += [m for m in meshes if m.triangles]
        return self

    def model(self, name, *meshes):
        """A mesh file for place, animate and objects. Returns its file name."""
        file = f"{self.ident}_{name}.spm"
        # One part per material: OpenGL only draws the last of several with the same
        groups = {}
        for m in meshes:
            groups.setdefault(m.material, Mesh(m.material)).join(m)
        meshes = [c for m in groups.values() for c in chunks(m, 0)]
        self.files[file] = lambda p: write_spm(p, meshes, self.textures)
        return file

    def glb(self, name, path, kind="solid", gloss=True, **options):
        """Model and material of a GLB file, see glb_to_mesh. Returns the mesh."""
        mesh, picture, g = glb_to_mesh(path, material=name, **options)
        self.material(name, picture, kind)
        if gloss and g.any():
            file = f"{self.ident}_{name}_g.png"
            self.files[file] = lambda p: write_png(p, g)
            line = self.materials[self.textures[name]]
            self.materials[self.textures[name]] = line.replace("/>", f' gloss-map="{file}"/>')
        return mesh

    def place(self, model, position, turn=(0, 0, 0), scale=1.0, inner=""):
        """A fixed copy of a model. turn: from hpr() or (0, heading, 0)."""
        scale = np.broadcast_to(scale, (3,))
        self.statics.append(
            f'    <static-object model="{model}" xyz="{fmt(position)}" '
            f'hpr="{fmt(turn, 2)}" scale="{fmt(scale)}"' +
            (f">{inner}</static-object>" if inner else "/>"))
        return self

    def moving_picture(self, mesh, dx=0.0, dy=0.0):
        """Scenery whose picture moves, in pictures per second (water, signs)."""
        name = f"{mesh.material}_move{len(self.statics)}"
        file = self.textures[mesh.material]
        return self.place(self.model(name, mesh), (0, 0, 0), inner=(
            f'<animated-texture name="{file}" dx="{dx:.4f}" dy="{dy:.4f}"/>'))

    def animate(self, model, position=(0, 0, 0), turn=(0, 0, 0), scale=1.0, curves=None,
                interaction="ghost", smooth=False, **more):
        """A moving object. curves: {"RotY": [(seconds, value), ...]}, channels
        LocX/Y/Z (world coordinates), RotX/Y/Z (degrees) and ScaleX/Y/Z. They
        repeat. more: attributes, e.g. glow="0 200 255", explode="y",
        shape="sphere", radius=2 for obstacles with interaction="explode"."""
        scale = np.broadcast_to(scale, (3,))
        a = {"id": f"{Path(model).stem}_{len(self.scene)}", "type": "animation", "model": model,
             "xyz": fmt(position), "hpr": fmt(turn, 2), "scale": fmt(scale),
             "interaction": interaction, "skeletal-animation": "false", "fps": 25}
        a.update({k.replace("_", "-"): v for k, v in more.items()})
        lines = [f"  <object {_attributes(a)}>"]
        for channel, points in (curves or {}).items():
            q = sorted(points)
            lines.append(f'    <curve channel="{channel}" interpolation='
                         f'"{"bezier" if smooth else "linear"}" extend="cyclic">')
            for i, (t, v) in enumerate(q):
                h = ""
                if smooth:      # flat ends, a third of the way to the next point
                    before = t - (t - q[i - 1][0]) / 3 if i else t - 0.1
                    after = t + (q[i + 1][0] - t) / 3 if i + 1 < len(q) else t + 0.1
                    h = f' h1="{before * 25 + 1:.3f} {v:.3f}" h2="{after * 25 + 1:.3f} {v:.3f}"'
                lines.append(f'      <p c="{t * 25 + 1:.3f} {v:.3f}"{h}/>')
            lines.append("    </curve>")
        self.scene += lines + ["  </object>"]
        return self

    # ---- light and air ----
    def sun(self, position=(100, 200, 100), diffuse=(255, 255, 255), ambient=(120, 120, 130),
            specular=(255, 255, 255), fog=None, fog_start=100.0, fog_end=600.0, fog_max=0.8):
        """position: where it stands, seen from the origin. fog: its colour. Only
        OpenGL shows fog, and only fog_start decides how thick it is."""
        c = lambda v: " ".join(str(int(x)) for x in v)
        self._sun = {"xyz": fmt(position, 2), "sun-diffuse": c(diffuse),
                     "sun-specular": c(specular), "ambient": c(ambient),
                     "fog": "true" if fog else "false"}
        if fog:
            self._sun.update({"fog-color": c(fog), "fog-start": f"{fog_start:.1f}",
                              "fog-end": f"{fog_end:.1f}", "fog-max": f"{fog_max:.2f}"})
        return self

    def sky(self, color=None, size=512, far=1000, flat=(0, 0, 0)):
        """Sky box from color(directions), see sky_pictures, or a flat colour."""
        self._far = far
        self._sky = f'<sky-color rgb="{" ".join(str(int(c)) for c in flat)}"/>'
        if color:
            names = []
            for name, picture in sky_pictures(color, size).items():
                file = f"{self.ident}_sky_{name}.jpg"
                self.files[file] = lambda p, x=picture: write_picture(p, x, 92)
                names.append(file)
            self._sky = f'<sky-box texture="{" ".join(names)}"/>'
        return self

    def light(self, position, color=(255, 255, 255), distance=20.0, energy=1.0):
        """Point light. Only the 32 nearest are drawn, and none makes shadows."""
        self.lights += 1
        self.scene.append(f'  <light xyz="{fmt(position)}" id="light_{self.lights}" '
                          f'distance="{distance:.1f}" energy="{energy:.2f}" '
                          f'color="{" ".join(str(int(c)) for c in color)}"/>')
        return self

    def particles(self, kind, position, h=0.0, clip=80):
        """kind: a file of data/gfx, or of the track folder. clip: metres from
        which it is no longer drawn."""
        self.scene.append(f'  <particle-emitter kind="{kind}" id="particles_{len(self.scene)}" '
                          f'xyz="{fmt(position)}" h="{h:.1f}" clip_distance="{int(clip)}" '
                          f'auto_emit="true"/>')
        return self

    def weather(self, particles="rain.xml", lightning=False, sound="rain"):
        self.scene.append(f'  <weather particles="{particles}" lightning='
                          f'"{str(bool(lightning)).lower()}" sound="{sound}"/>')
        return self

    def sound(self, file, position, volume=1.0, distance=100.0, rolloff=0.1):
        self.scene.append(f'  <object type="sfx-emitter" id="sound_{len(self.scene)}" '
                          f'sound="{file}" rolloff="{rolloff}" volume="{volume}" '
                          f'max_dist="{distance}" xyz="{fmt(position)}" hpr="0 0 0" scale="1 1 1"/>')
        return self

    def library(self, name, position, turn=(0, 0, 0), scale=1.0):
        """An object of stk-assets/library, e.g. "stklib_pinetree_b"."""
        x, y, z = position
        self.scene.append(f'  <library name="{name}" id="{name}_{len(self.scene)}" xyz="{fmt((x, y, z))}" '
                          f'hpr="{fmt(turn, 2)}" scale="{fmt(np.broadcast_to(scale, (3,)))}"/>')
        return self

    def end_cameras(self, places):
        """Cameras beside the road after the race. places: (position, distance)
        from which each one takes over. MK_TEST_END_CAMERA=1 uses them always."""
        self.scene.append("  <end-cameras>")
        self.scene += [f'    <camera type="static_follow_kart" xyz="{fmt(p)}" distance="{d:.1f}"/>'
                       for p, d in places]
        self.scene.append("  </end-cameras>")
        return self

    # ---- racing ----
    def driveline(self, main, branches=(), quad=QUAD_LENGTH, width=0.9,
                  heights=(-1.5, 4.5)):
        """What the computer drives on, the lap and the minimap. main starts at the
        finish line. branches: open lines that begin and end on another road.
        width: share of the road. heights: how far below and above a level quad a
        kart still belongs to it; must be less than the room under a crossing."""
        self.main, self.branches, self.heights = main, list(branches), heights
        self.quads, self.graph = [], []
        roads = [(main, 0, len(self._quads(main, quad, width)))]
        n = roads[0][2]
        self.graph.append(f'  <edge-loop from="0" to="{n - 1}"/>')
        for b in self.branches:
            first = len(self.quads)
            count = len(self._quads(b, quad, width))
            last = first + count - 1
            if count > 1:
                self.graph.append(f'  <edge-line from="{first}" to="{last}"/>')
            centers = np.array([q.mean(0) for q in self.quads[:first]])
            ends = np.array([(q[2] + q[3]) / 2 for q in self.quads[:first]])
            begins = np.array([(q[0] + q[1]) / 2 for q in self.quads[:first]])
            # The road before the fork ends where the branch begins
            a = int(np.argmin(np.linalg.norm(ends - b.p[0], axis=1)))
            c = int(np.argmin(np.linalg.norm(begins - b.p[-1], axis=1)))
            for i, where in ((a, "begins"), (c, "ends")):
                gap = np.linalg.norm(centers[i] - b.p[0 if where == "begins" else -1])
                if gap > quad * 2:
                    print(f"[trackkit] a branch {where} {gap:.1f} m from the next road")
            self.graph.append(f'  <edge from="{a}" to="{first}"/>')
            self.graph.append(f'  <edge from="{last}" to="{c}"/>')
        return self

    def _quads(self, path, length, width):
        q = path.resampled(length)
        left, right = q.offset(-q.half * width), q.offset(q.half * width)
        n = len(q)
        new = [np.array([left[i], right[i], right[(i + 1) % n], left[(i + 1) % n]])
               for i in range(n if q.closed else n - 1)]
        self.quads += new
        return new

    def check_lines(self, places, margin=0.6, path=None):
        """places: metres on the main road, in driving order. Every way has to
        cross them all, so don't put one beside a branch. The lap line is the
        start of the main road. margin: how far a line reaches over the edges, one
        number or one per place. It has to reach the walls, or karts get past it."""
        path = path or self.main
        margin = np.broadcast_to(margin, (len(places),))
        n = len(places)
        self.checks = ['    <check-lap kind="lap" same-group="0" other-ids="1"/>']
        for i, s in enumerate(places):
            # In the middle of a quad, whose normal is up for the line
            count = max(1, round(path.length / QUAD_LENGTH))
            s = (math.floor(s / path.length * count) + 0.5) * path.length / count
            half = path.half[path.index(s)] + margin[i]
            a, b = path.at(s, -half), path.at(s, half)
            self.checks.append(
                f'    <check-line kind="activate" same-group="{i + 1}" '
                f'other-ids="{(i + 2) % (n + 1)}" p1="{fmt(a)}" p2="{fmt(b)}"/>')
        return self

    def start_grid(self, columns=3, across=3.0, rows=4.5, lift=0.3):
        """Rows of karts behind the lap line, made by the game for any number of
        karts and in both directions. The place has to be nearly level."""
        self.grid = (f'  <default-start karts-per-row="{columns}" '
                     f'forwards-distance="{rows / columns:.3f}" '
                     f'sidewards-distance="{across:.3f}" upwards-distance="{lift:.3f}"/>')
        return self

    def start(self, position, h):
        """Instead of start_grid: one place after the other, the first is in
        front. Only for tracks that can't be driven backwards (reverse="N")."""
        self.starts.append((np.asarray(position, float), h))
        return self

    def item(self, kind, s, lateral=0.0, path=None):
        """kind: item (box), banana, small-nitro or big-nitro. lateral: metres
        from the middle, one or several."""
        path = path or self.main
        p, m = path.frame(s)
        for x in np.atleast_1d(lateral):
            q = p + m @ np.array([x, 0.3, 0.0])
            self.items.append(f'  <{kind} x="{q[0]:.3f}" y="{q[1]:.3f}" z="{q[2]:.3f}" '
                              f'surface-normal="{fmt(m[:, 1])}" drop="true"/>')
        return self

    def zipper(self, s, lateral=0.0, width=3.0, length=6.0, path=None, lift=0.06,
               speed=12.0, seconds=2.5):
        """A pad that makes karts faster. The game draws the moving belt."""
        name = "zipper"
        if name not in self.textures:
            u, v = grid(64)
            arrow = ((v + np.abs(u - 0.5)) * 2 % 1.0) < 0.35
            picture = np.dstack([blend((0.02, 0.1, 0.2), (0.3, 0.95, 1.0), arrow), np.ones((64, 64))])
            file = f"{self.ident}_zipper.png"
            self.files[file] = lambda p: write_png(p, picture)
            self.textures[name] = file
            self._material({"name": file, "shader": "alphablend", "backface-culling": "N"},
                           f'<zipper duration="{seconds}" max-speed-increase="{speed}" '
                           f'fade-out-time="2.0" speed-gain="5.0" min-speed="0.0"/>')
        path = path or self.main
        part = np.linspace(s, s + length, 5)
        rows = [path.frame(x) for x in part]
        p = np.concatenate([[c + m @ [lateral + k * width / 2, lift, 0] for c, m in rows]
                            for k in (-1, 1)])
        n = np.concatenate([[m[:, 1] for _, m in rows]] * 2)
        uv = np.concatenate([np.stack([np.full(5, k), np.linspace(1, 0, 5)], 1) for k in (0, 1)])
        q = np.arange(4)
        self.pads.append(Mesh(name).add(p, n, uv, np.stack(
            [q, q + 1, q + 6, q, q + 6, q + 5], 1)))
        return self

    def road(self, path, others=(), material=None, surface="road", wall=1.0, kerb=None,
             wall_material=None, verge=0.0, verge_material=None, verge_surface=None, tile=8.0,
             fence=0.0, cuts=4, minor=False):
        """A road with everything it needs, for a first version. others: roads that
        it meets on the same level; there are no walls where they meet. minor:
        the other roads are on top there, so set it for branches.
        wall: height, 0 for none. fence: the collision goes this much higher.
        verge: width of the strip between road and wall."""
        if surface not in self.surfaces:
            self.surface(surface)
        if wall and "wall" not in self.surfaces:
            self.surface("wall")
        fine = path.resampled(min(path.spacing, 1.0)) if others else path
        if material:
            seen = across(cuts)
            if minor:           # 5 cm lower where it overlaps, against flicker
                seen = [(k, x, y - 0.05 * np.any([o.covers(path.offset(k * path.half))
                                                  for o in others], axis=0)) for k, x, y in seen]
            self.add(sweep(path, seen, material, v=tile))
        self.collide(sweep(path, across(cuts), surface))
        gap = max(verge, 0.8 if kerb else 0.0)
        for side in (-1, 1):
            # Walls end where they meet the wall of the other road
            free = fine.clear_of(others, side * (fine.half + gap), gap)
            clear = fine.clear_of(others, side * fine.half)
            open_ = clear.copy()        # a bit longer, so that no corner is missing
            for k in (1, 2):
                open_[k:] |= clear[:-k]
                open_[:-k] |= clear[k:]
            if gap:
                q = verge_profile(side, gap)
                if verge_material:
                    self.add(sweep(fine, q, verge_material, v=tile, u=tile, mask=open_))
                elif material:      # no hole where a kerb ends at a fork
                    low = [(k, x, y - 0.03) for k, x, y in q]
                    self.add(sweep(fine, low, material, v=tile, u=tile, mask=open_))
                self.collide(sweep(fine, q, verge_surface or surface, mask=open_))
            if kerb:
                clear = clear & fine.clear_of(others, side * (fine.half + 0.8))
                self.add(sweep(fine, kerb_profile(side), kerb, v=4.0, mask=clear))
            if wall:
                q = wall_profile(side, wall, gap=gap)
                if wall_material:
                    self.add(sweep(fine, q, wall_material, v=4.0, u=4.0, mask=free, caps=True))
                high = wall_profile(side, wall + fence, gap=gap)
                self.collide(sweep(fine, high, "wall", mask=free, caps=True))
        return self

    # ---- writing ----
    def license(self, files, copyright_, license_="CC-BY-SA 4.0", comment=""):
        """An entry of licenses.txt. files: e.g. "*" or "*.png"."""
        self.licenses.append((files, copyright_, license_, comment))
        return self

    def write(self):
        """Writes all files, and removes those of an earlier run from the folder."""
        self.dir.mkdir(parents=True, exist_ok=True)
        listing = self.dir / "generated.txt"
        old = set(listing.read_text(encoding="utf-8").split("\n")) if listing.exists() else set()
        written = set()

        def save(name, content):
            path = self.dir / name
            if callable(content):
                content(path)
            else:
                path.write_text(content, encoding="utf-8", newline="\n")
            written.add(name)

        lines, groups = [], {}
        for mesh, chunk in self.visual:
            groups.setdefault((mesh.material, chunk), Mesh(mesh.material)).join(mesh)
        for (name, chunk), mesh in groups.items():
            for i, part in enumerate(chunks(mesh, chunk)):
                file = f"{self.ident}_v_{name}_{int(chunk)}_{i}.spm"
                save(file, lambda p: write_spm(p, part, self.textures))
                lines.append(f'    <static-object model="{file}" xyz="0 0 0" hpr="0 0 0"/>')
        groups = {}
        for mesh in self.solid:
            groups.setdefault(mesh.material, Mesh(mesh.material)).join(mesh)
        low, high = np.full(3, np.inf), np.full(3, -np.inf)
        for name, mesh in groups.items():
            low, high = np.minimum(low, mesh.bounds()[0]), np.maximum(high, mesh.bounds()[1])
            for i, part in enumerate(chunks(mesh, 0)):
                file = f"{self.ident}_c_{name}_{i}.spm"
                save(file, lambda p: write_spm(p, part, self.surfaces))
                lines.append(f'    <static-object model="{file}" xyz="0 0 0" hpr="0 0 0" '
                             f'interaction="physics-only"/>')
        if self.pads:
            file = f"{self.ident}_zippers.spm"
            save(file, lambda p: write_spm(p, Mesh("zipper").join(*self.pads), self.textures))
            lines.append(f'    <static-object model="{file}" xyz="0 0 0" hpr="0 0 0" '
                         f'interaction="ghost-texture"/>')
        # Projectiles explode outside of the box around the main model, and a
        # kart below it is lost. So this model consists of two corners.
        if not np.isfinite(low).all():
            raise ValueError("the track has no collision mesh")
        side, below, above = self.space
        low, high = low - [side, below, side], high + [side, above, side]
        corner = Mesh(next(iter(groups)))
        for c, k in ((low, 0.01), (high, -0.01)):
            corner.add([c, c + [k, 0, 0], c + [0, 0, k]], Y, (0, 0), [[0, 2, 1]])
        self.textures["_corner"] = f"{self.ident}_corner.png"
        self._material({"name": self.textures["_corner"], "ignore": "Y"})
        save(self.textures["_corner"], lambda p: write_png(p, solid((0, 0, 0))))
        save(f"{self.ident}_main.spm", lambda p: write_spm(p, corner.using("_corner"), self.textures))
        for name, content in self.files.items():
            save(name, content)

        scene = ['<?xml version="1.0"?>', "<scene>", f"  <sun {_attributes(self._sun)}/>",
                 f"  {self._sky}", f'  <camera far="{self._far}"/>',
                 f'  <track model="{self.ident}_main.spm" x="0" y="0" z="0">',
                 *lines, *self.statics, "  </track>", "  <checks>", *self.checks, "  </checks>"]
        scene += [f'  <start position="{i}" x="{p[0]:.3f}" y="{p[1]:.3f}" z="{p[2]:.3f}" h="{h:.2f}"/>'
                  for i, (p, h) in enumerate(self.starts)]
        if self.grid and not self.starts:
            scene.append(self.grid)
        save("scene.xml", "\n".join(scene + self.items + self.scene + ["</scene>"]) + "\n")
        save("materials.xml", "\n".join(['<?xml version="1.0"?>', "<materials>",
                                         *self.materials.values(), "</materials>"]) + "\n")
        quads = [f'  <quad p0="{fmt(q[0])}" p1="{fmt(q[1])}" p2="{fmt(q[2])}" p3="{fmt(q[3])}"/>'
                 for q in self.quads]
        save("quads.xml", "\n".join(['<?xml version="1.0"?>', "<quads>",
             f'  <height-testing min="{self.heights[0]}" max="{self.heights[1]}"/>',
             *quads, "</quads>"]) + "\n")
        save("graph.xml", "\n".join(['<?xml version="1.0"?>', "<graph>",
             f'  <node-list from-quad="0" to-quad="{len(self.quads) - 1}"/>',
             *self.graph, "</graph>"]) + "\n")
        info = {"name": self.name, "version": 7, "groups": "minkowski",
                "designer": "Robson Christie", "music": "highway_gravel.music",
                "screenshot": "screenshot.jpg", "smooth-normals": "true",
                "default-number-of-laps": self.info.pop("laps", 3), "reverse": "N",
                "clouds": "N", "is-during-day": "Y", "shadows": "Y"}
        info.update({k.replace("_", "-"): v for k, v in self.info.items()})
        self.info["laps"] = info["default-number-of-laps"]
        save("track.xml", '<?xml version="1.0"?>\n<track ' + "\n       ".join(
            f"{k}={quoteattr(str(v))}" for k, v in info.items()) + ">\n</track>\n")
        if self.licenses:
            text = ["Format: https://debian.org/doc/packaging-manuals/copyright-format/1.0/",
                    f"Upstream-Name: {self.name.split('|')[0]} track for Minkowski Kart", ""]
            for files, who, what, comment in self.licenses:
                text += [f"Files: {files}", f"Copyright: {who}", f"License: {what}"]
                text += [f"Comment: {comment}"] if comment else []
                text.append("")
            save("licenses.txt", "\n".join(text))
        if not (self.dir / info["screenshot"]).exists():
            write_picture(self.dir / info["screenshot"], self.map_picture())
        for name in old - written - {"", "generated.txt"}:
            (self.dir / name).unlink(missing_ok=True)
        listing.write_text("\n".join(sorted(written)) + "\n", encoding="utf-8", newline="\n")
        print(f"[trackkit] {self.dir}: {len(written)} files, "
              f"{sum(f.stat().st_size for f in self.dir.iterdir() if f.is_file()) / 1e6:.1f} MB")
        return self

    def map_picture(self, size=512):
        """The roads from above, height as brightness."""
        q = np.array(self.quads)
        low, high = q.min((0, 1)), q.max((0, 1))
        k = (size - 60) / max(high[0] - low[0], high[2] - low[2])
        out = np.full((size, size, 3), 0.07)
        order = np.argsort(q[:, :, 1].mean(1))
        a = np.linspace(0, 1, 40)
        u, v = np.meshgrid(a, a)
        for i in order:
            p = q[i]
            w = ((1 - u) * (1 - v))[..., None] * p[0] + (u * (1 - v))[..., None] * p[1] + \
                (u * v)[..., None] * p[2] + ((1 - u) * v)[..., None] * p[3]
            x = ((w[..., 0] - (low[0] + high[0]) / 2) * k + size / 2).astype(int).clip(0, size - 1)
            y = (size / 2 - (w[..., 2] - (low[2] + high[2]) / 2) * k).astype(int).clip(0, size - 1)
            h = (p[:, 1].mean() - low[1]) / max(high[1] - low[1], 5.0)
            out[y, x] = (1.0, 0.8, 0.1) if i == 0 else np.array([0.35, 0.45, 0.6]) + 0.4 * h
        return out


def _attributes(a):
    return " ".join(f"{k}={quoteattr(str(v))}" for k, v in a.items())


# --------------------------------------------------------------------------- #
# Checks
# --------------------------------------------------------------------------- #
class Collision:
    """Casts short rays against triangles."""

    def __init__(self, a, b, c, cell=4.0):
        self.a, self.e1, self.e2 = a, b - a, c - a
        self.n = unit(np.cross(self.e1, self.e2))
        self.cell = cell
        # Larger by the largest distance between a hit and the next sample of cast,
        # or rays near the corner of a cell miss
        low = np.floor(np.minimum(np.minimum(a, b), c) / cell - 0.25).astype(int)
        high = np.floor(np.maximum(np.maximum(a, b), c) / cell + 0.25).astype(int)
        size = np.prod(high - low + 1, axis=1)
        self.cells, self.big = {}, np.flatnonzero(size > 400)
        for i in np.flatnonzero(size <= 400):
            for x in range(low[i, 0], high[i, 0] + 1):
                for y in range(low[i, 1], high[i, 1] + 1):
                    for z in range(low[i, 2], high[i, 2] + 1):
                        self.cells.setdefault((x, y, z), []).append(i)

    def cast(self, start, end):
        """Share of the way (inf: nothing hit) and triangle, for each ray."""
        start, end = np.atleast_2d(start), np.atleast_2d(end)
        best, which = np.full(len(start), np.inf), np.full(len(start), -1)
        steps = max(1, int(np.ceil(np.linalg.norm(end - start, axis=1).max() / self.cell)))
        groups = {}
        for k in range(2 * steps + 1):
            at = np.floor((start + (end - start) * k / (2 * steps)) / self.cell).astype(int)
            for i, c in enumerate(map(tuple, at)):
                groups.setdefault(c, set()).add(i)
        jobs = [(sorted(rays), self.cells.get(c)) for c, rays in groups.items()]
        if len(self.big):
            jobs.append((range(len(start)), self.big))
        for rays, triangles in jobs:
            if triangles is None or not len(triangles):
                continue
            rays, t = np.asarray(rays), np.asarray(triangles)
            for r in range(0, len(rays), 2000):
                r = rays[r:r + 2000]
                d = (end - start)[r][:, None]
                o = start[r][:, None] - self.a[t][None]
                h = np.cross(d, self.e2[t][None])
                det = dot(self.e1[t][None], h)
                safe = np.where(np.abs(det) < 1e-12, np.nan, det)
                u = dot(o, h) / safe
                q = np.cross(o, self.e1[t][None])
                v = dot(d, q) / safe
                w = dot(self.e2[t][None], q) / safe
                with np.errstate(invalid="ignore"):
                    ok = (u >= -1e-6) & (v >= -1e-6) & (u + v <= 1 + 1e-6) & (w >= 0) & (w <= 1)
                w = np.where(ok, w, np.inf)
                k = np.argmin(w, 1)
                near = w[np.arange(len(r)), k]
                better = near < best[r]
                best[r[better]], which[r[better]] = near[better], t[k[better]]
        return best, which


def load_graph(folder):
    """Quads [n, 4, 3], successors of each quad and the heights of quads.xml."""
    root = ET.parse(Path(folder) / "quads.xml").getroot()
    quads, heights = [], (-1.0, 5.0)
    for e in root:
        if e.tag == "height-testing":
            heights = float(e.get("min")), float(e.get("max"))
        elif e.tag == "quad":
            q = []
            for k in range(4):
                v = e.get(f"p{k}")
                if ":" in v:
                    i, j = map(int, v.split(":"))
                    q.append(quads[i][j])
                else:
                    q.append([float(x) for x in v.split()])
            quads.append(q)
    after = [[] for _ in quads]
    file = Path(folder) / "graph.xml"
    for e in ET.parse(file).getroot() if file.exists() else ():
        if e.tag.startswith("edge"):
            a, b = int(e.get("from")), int(e.get("to"))
            if e.tag == "edge":
                after[a].append(b)
            else:
                for i in range(a, b):
                    after[i].append(i + 1)
                if e.tag == "edge-loop":
                    after[b].append(a)
    for i, x in enumerate(after):
        if not x:
            x.append((i + 1) % len(quads))
    return np.array(quads, float), after, heights


def _placed(e):
    """Matrix and position of an object of scene.xml."""
    get = lambda k, d: np.array([float(x) for x in e.get(k, d).split()])
    turn, scale = np.radians(get("hpr", "0 0 0")), get("scale", "1 1 1")
    (cx, cy, cz), (sx, sy, sz) = np.cos(turn), np.sin(turn)
    r = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]]) @ \
        np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]]) @ \
        np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]]) * scale
    return r, get("xyz", "0 0 0")


def load_materials(folder):
    out = {}
    file = Path(folder) / "materials.xml"
    for e in ET.parse(file).getroot() if file.exists() else ():
        out[e.get("name", "").lower()] = {k.lower(): v for k, v in e.attrib.items()}
    return out


def load_collision(folder, scene):
    """All triangles that karts drive on or hit, with their materials."""
    folder = Path(folder)
    materials = load_materials(folder)
    yes = lambda m, k: str(m.get(k, "N")).lower() in ("y", "yes", "true", "1")
    tri, names = [], []
    node = scene.find("track")
    for e in [node] + list(node):
        if not e.get("model") or e.get("interaction") == "ghost-texture":
            continue
        path = folder / e.get("model")
        if not path.exists():
            continue
        r, xyz = _placed(e)
        for texture, p, n, _, t in read_spm(path):
            if yes(materials.get(texture.lower(), {}), "ignore"):
                continue
            tri.append((p @ r.T + xyz)[t])
            names += [texture.lower()] * len(t)
    return np.concatenate(tri) if tri else np.zeros((0, 3, 3)), np.array(names), materials


def _visible(folder, scene, materials, points, reach=14.0):
    """Triangles near the points of all scenery that doesn't move and can't be
    seen through, with their pictures."""
    near = {tuple(k) for k in np.unique(np.floor(points / reach).astype(int), axis=0)}
    near |= {(a + i, b + j, c + k) for a, b, c in near for i in (-1, 0, 1) for j in (-1, 0, 1) for k in (-1, 0, 1)}
    tri, names, files = [], [], {}
    for e in list(scene.find("track")) + [x for x in scene.findall("object") if x.get("model")]:
        path = Path(folder) / e.get("model", "")
        if e.get("interaction") == "physics-only" or e.get("type") == "animation" or not path.is_file():
            continue
        r, xyz = _placed(e)
        if path not in files:
            files[path] = read_spm(path)
        for texture, p, _, _, t in files[path]:
            if materials.get(texture.lower(), {}).get("shader", "solid") not in ("solid", "unlit", "normalmap"):
                continue
            q = (p @ r.T + xyz)[t]
            cell = np.floor(q.mean(1) / reach).astype(int)
            large = np.ptp(q, axis=1).max(1) > reach
            keep = large | np.array([tuple(x) in near for x in cell], bool)
            tri.append(q[keep])
            names += [texture.lower()] * int(keep.sum())
    return np.concatenate(tri) if tri else np.zeros((0, 3, 3)), names


class _Line:
    """A check line, as in check_line.cpp."""

    def __init__(self, e, quads, normals, inside):
        p1, p2 = ([float(x) for x in e.get(k).split()] for k in ("p1", "p2"))
        up = Y
        if len(p1) == 2 or e.get("min-height"):
            h = float(e.get("min-height", 0))
            p1, p2 = np.array([p1[0], h, p1[-1]]), np.array([p2[0], h, p2[-1]])
        else:
            p1, p2 = np.array(p1), np.array(p2)
            sector = inside((p1 + p2) / 2)
            if sector is not None:
                up = normals[sector]
        self.a, self.d, self.up = p1, p2 - p1, up
        self.middle, self.n = (p1 + p2) / 2, np.cross(p2 - p1, up)

    def crossed(self, p, q):
        a, b = dot(p - self.a, self.n), dot(q - self.a, self.n)
        if a * b > 0 or a == b:
            return False
        x = p + (q - p) * (a / (a - b)) - self.a
        k = np.linalg.lstsq(np.column_stack([self.d, self.up]), x, rcond=None)[0]
        return 0 <= k[0] <= 1 and -1.0 <= k[1] <= 4.0


def validate(folder, quiet=False):
    """Checks a track folder. Returns the list of errors; notes are printed."""
    folder = Path(folder)
    errors, notes, facts = [], [], []
    quads, after, heights = load_graph(folder)
    scene = ET.parse(folder / "scene.xml").getroot()
    n = len(quads)
    c = quads.mean(1)
    begin, end = quads[:, :2].mean(1), quads[:, 2:].mean(1)
    # As in Graph::createQuad: up, if p0 is left and p1 right
    normal = -unit(np.cross(quads[:, 1] - quads[:, 0], quads[:, 2] - quads[:, 0]) +
                   np.cross(quads[:, 2] - quads[:, 0], quads[:, 3] - quads[:, 0]))
    steep = np.arccos(np.clip(normal[:, 1], -1, 1)) > 0.5     # 3D quads
    where = lambda i: f"quad {i} at {fmt(c[i], 0)}"

    def worst(name, values, limit, text, scale=1.0, unit_="", smaller=False):
        k = int(np.argmin(values) if smaller else np.argmax(values))
        facts.append(f"{name} {values[k] * scale:.1f}{unit_} at {where(k)}")
        bad = np.flatnonzero(values < limit if smaller else values > limit)
        if len(bad):
            errors.append(f"{text}: {len(bad)} quads, worst {values[k] * scale:.1f}{unit_} at {where(k)}")

    # ---- driveline ----
    if normal[0, 1] < 0 and normal[:, 1].mean() < 0:
        errors.append("the quads are upside down: p0 has to be left, p1 right, p2 and p3 ahead")
    first = [x[0] for x in after]
    way, i, seen = [], 0, set()
    while i not in seen:
        seen.add(i)
        way.append(i)
        i = first[i]
    if i != 0:
        errors.append(f"the first successors lead from quad 0 to quad {i}, not back to 0")
    step = np.linalg.norm(begin[[first[i] for i in range(n)]] - begin, axis=1)
    if scene.find("wormhole") is not None:       # the way through one is only its road
        step = np.where(step > 100, np.linalg.norm(end - begin, axis=1), step)
    lap = step[way].sum()
    before = [[] for _ in range(n)]
    for a, x in enumerate(after):
        for b in x:
            before[b].append(a)
    lost = [i for i in range(n) if not before[i]]
    if lost:
        errors.append(f"quads without a way to them: {lost[:10]}")
    # Longest way from the start, as the game measures the lap
    order, state = [], [0] * n
    stack = [(0, iter(after[0]))]
    state[0] = 1
    while stack:
        i, it = stack[-1]
        for b in it:
            if b != 0 and state[b] == 0:
                state[b] = 1
                stack.append((b, iter(after[b])))
                break
            if b != 0 and state[b] == 1:
                errors.append(f"a loop that doesn't pass quad 0, at {where(b)}")
        else:
            state[i] = 2
            order.append(i)
            stack.pop()
    order = order[::-1]
    longest, shortest = np.full(n, -np.inf), np.full(n, np.inf)
    longest[0] = shortest[0] = 0
    ends = []
    for i in order:
        for b in after[i]:
            d = np.linalg.norm(begin[b] - begin[i]) if b != first[i] else step[i]
            if b == 0:
                ends.append((shortest[i] + d, longest[i] + d))
            else:
                longest[b], shortest[b] = max(longest[b], longest[i] + d), min(shortest[b], shortest[i] + d)
    forks = sum(len(x) > 1 for x in after)
    facts.append(f"lap {lap:.0f} m, {n} quads, {forks} forks" + (
        f", ways from {min(e[0] for e in ends):.0f} to {max(e[1] for e in ends):.0f} m" if forks and ends else ""))
    length = np.linalg.norm(end - begin, axis=1)
    width = (np.linalg.norm(quads[:, 1] - quads[:, 0], axis=1) +
             np.linalg.norm(quads[:, 2] - quads[:, 3], axis=1)) / 2
    facts.append(f"quads {length.min():.1f} to {length.max():.1f} m long, {width.min():.1f} to {width.max():.1f} m wide")
    if length.max() > 14:
        notes.append(f"long quads (more than 14 m) make computer drivers imprecise: {where(int(length.argmax()))}")
    for i, x in enumerate(after):
        for k, b in enumerate(x):
            gap = np.linalg.norm(end[i] - begin[b])
            edge = max(np.linalg.norm(quads[i, 3] - quads[b, 0]), np.linalg.norm(quads[i, 2] - quads[b, 1]))
            fork = len(x) > 1 or len(before[b]) > 1
            if gap > 100 and scene.find("wormhole") is not None:
                facts.append(f"through a wormhole at {fmt(end[i], 0)}")
            elif gap > (6.0 if fork else 0.5) or not fork and edge > 1.0:
                errors.append(f"gap of {max(gap, edge):.1f} m between quads {i} and {b} at {fmt(end[i], 0)}")
    ahead = unit(end - begin)
    slope = np.abs(ahead[:, 1]) / np.maximum(np.hypot(ahead[:, 0], ahead[:, 2]), 1e-6)
    # Radius in the plane of the road, over about 12 m
    angle = np.zeros(n)
    for i in range(n):
        j, s = i, 0.0
        while s < 12.0:
            s += step[j] or 1.0
            j = first[j]
        a, b = (unit(v - normal[i] * dot(v, normal[i])) for v in (ahead[i], ahead[j]))
        angle[i] = math.acos(max(-1.0, min(1.0, float(dot(a, b))))) / s
    worst("corner radius", 1 / np.maximum(angle, 1e-4), MIN_RADIUS - 0.5,
          f"corners tighter than {MIN_RADIUS:.0f} m", 1, " m", True)
    if steep.any():
        facts.append(f"{steep.sum()} quads are steeper than 28 degrees and are 3D")

    # ---- collision ----
    across_, along_ = 13, max(4, min(20, math.ceil(length.max() / 0.7)))
    tri, names, materials = load_collision(folder, scene)
    if not len(tri):
        errors.append("no collision mesh")
        return _report(folder, errors, notes, facts, quiet)
    solid_ = Collision(tri[:, 0], tri[:, 1], tri[:, 2])
    gu, gv = [x.ravel() for x in np.meshgrid(
        np.linspace(0.02, 0.98, across_), np.linspace(0.05, 0.95, along_))]
    w = np.stack([(1 - gu) * (1 - gv), gu * (1 - gv), gu * gv, (1 - gu) * gv], 1)
    p = np.einsum("kj,ijx->ikx", w, quads)
    up = np.repeat(normal, len(gu), 0)
    q = p.reshape(-1, 3)
    hit, which = solid_.cast(q + up * 1.0, q - up * 1.5)
    height = 1.0 - hit * 2.5
    miss = ~np.isfinite(hit)
    if miss.any():
        k = np.flatnonzero(miss)
        errors.append(f"{len(k)} of {len(q)} points of the driveline have no road below them (hole, or the quad is "
                      f"beside the road), first at {fmt(q[k[0]], 1)}, quads {sorted({int(x) for x in k // len(gu)})[:12]}")
    ok = ~miss
    if ok.any():
        facts.append(f"road {height[ok].min() * 100:.0f} to {height[ok].max() * 100:.0f} cm from the driveline")
        off = ok & (np.abs(height) > 0.35)
        if off.any():
            errors.append(f"{off.sum()} points of quads are more than 35 cm off the road, first at "
                          f"{fmt(q[np.flatnonzero(off)[0]], 1)}")
        # The steps between neighbours across the road
        h = np.where(miss, np.nan, height).reshape(n, along_, across_)
        jump = np.nan_to_num(np.abs(np.diff(h, n=2, axis=2))).max((1, 2))
        if (jump > 0.15).any():
            notes.append(f"uneven across the road by {jump.max() * 100:.0f} cm at {where(int(np.argmax(jump)))}")
        gravity = np.array([str(materials.get(names[k], {}).get("has-gravity", "N")).lower() in ("y", "yes", "true")
                            if k >= 0 else True for k in which]).reshape(n, -1)
        # Where the road pulls, karts don't notice how steep it is
        pulls = gravity.all(1)
        worst("slope", np.where(steep | pulls, 0, slope), MAX_SLOPE + 0.003, f"steeper than {MAX_SLOPE:.0%}", 100, "%")
        if pulls.any():
            facts.append(f"{pulls.sum()} quads have gravity towards the road, there up to {slope[pulls & ~steep].max(initial=0) * 100:.0f}% steep")
        tilt = np.degrees(np.arccos(np.clip(normal[:, 1], -1, 1)))
        slip = (tilt > 25) & ~pulls
        if slip.any():
            errors.append(f"{slip.sum()} quads lean more than 25 degrees without has-gravity, so karts slip: "
                          f"{where(int(np.flatnonzero(slip)[0]))}")
        facts.append(f"largest lean {tilt.max():.0f} degrees")
        # Room above the road
        over, what = solid_.cast(q + up * 0.6, q + up * 12.0)
        room = 0.6 + over * 11.4
        low = np.flatnonzero(room < MIN_CLEARANCE)
        if np.isfinite(room).any():
            k = int(np.argmin(room))
            facts.append(f"lowest ceiling {room[k]:.1f} m at {fmt(q[k], 0)}")
        if len(low):
            errors.append(f"less than {MIN_CLEARANCE} m clear height: {len(low)} points, lowest {room[low].min():.1f} m "
                          f"at {fmt(q[low[int(np.argmin(room[low]))]], 0)} ({names[what[low[0]]]})")

    # ---- scenery on the road, and beside it up to the walls ----
    side = unit(quads[:, 1] - quads[:, 0])
    beside = []
    for s in (-1, 1):
        half = width / 2
        wall = solid_.cast(c + normal * 0.6, c + normal * 0.6 + s * side * 15)[0] * 15
        reach = np.where(np.isfinite(wall), wall - 0.3, half)
        for f in np.linspace(0.25, 1, 4):
            beside.append((c + s * side * (half + (np.maximum(reach, half) - half) * f)[:, None], normal))
    x = np.concatenate([q] + [a for a, _ in beside])
    u = np.concatenate([up] + [b for _, b in beside])
    seen_, kinds = _visible(folder, scene, materials, x)
    if len(seen_):
        cover, which_ = Collision(seen_[:, 0], seen_[:, 1], seen_[:, 2]).cast(x + u * 3.0, x + u * -0.5)
        # Above the surface that karts drive on, which can differ from the driveline
        floor = solid_.cast(x + u * 1.0, x - u * 1.5)[0]
        cover, floor = (np.where(np.isfinite(a), a, np.nan) for a in (cover, floor))
        lift = (3.0 - cover * 3.5) - (1.0 - floor * 2.5)
        bad = np.flatnonzero(np.nan_to_num(lift) > 0.10)
        if len(bad):
            k = bad[int(np.argmax(lift[bad]))]
            errors.append(f"scenery hides the road at {len(bad)} of {len(x)} points, worst {lift[k]:.2f} m above it at "
                          f"{fmt(x[k], 0)} ({', '.join(sorted({kinds[which_[i]] for i in bad})[:5])})")

    # ---- crossings ----
    flat = np.flatnonzero(~steep)
    crossing = {}
    for i in flat:
        near = flat[(np.abs(c[flat, 0] - c[i, 0]) < 14) & (np.abs(c[flat, 2] - c[i, 2]) < 14)]
        for j in near:
            if j <= i:
                continue
            for pts, k in ((p[i], j), (p[j], i)):
                inside = _inside(quads[k], pts)
                if inside.any():
                    gap = abs(float(pts[inside, 1].mean() - c[k, 1]))
                    if gap > 1.5:
                        crossing[(i, j)] = min(gap, crossing.get((i, j), 99.0))
    if crossing:
        key = min(crossing, key=crossing.get)
        spots = []
        for (i, j), gap in sorted(crossing.items(), key=lambda x: x[1]):
            if all(np.linalg.norm(c[i] - c[k]) > 40 for k, _ in spots):
                spots.append((i, gap))
        facts.append("crossings: " + ", ".join(f"{g:.1f} m at {fmt(c[i], 0)}" for i, g in spots))
        if crossing[key] < MIN_CLEARANCE:
            errors.append(f"roads cross with only {crossing[key]:.1f} m between them, quads {int(key[0])} and {int(key[1])}")
        if heights[1] > crossing[key] - 1.0:
            errors.append(f"height-testing max {heights[1]} is too large for a crossing of {crossing[key]:.1f} m: "
                          "karts on the bridge would count as below it")

    # ---- laps ----
    def inside(x):
        for i in range(n):
            if steep[i]:
                d = dot(x - c[i], normal[i])
                if -1 <= d <= 5 and _inside_3d(quads[i], normal[i], x):
                    return i
            elif heights[0] <= x[1] - quads[i, :, 1].min() and x[1] - quads[i, :, 1].max() <= heights[1] \
                    and _inside(quads[i], x[None])[0]:
                return i
        return None

    backwards = ET.parse(folder / "track.xml").getroot().get("reverse", "N").upper() == "Y"
    checks = list(scene.find("checks")) if scene.find("checks") is not None else []
    lines = {i: _Line(e, quads, normal, inside) for i, e in enumerate(checks) if e.tag == "check-line"}
    ids = lambda e, k: [int(x) for x in e.get(k, "").split()]
    if not any(e.tag == "check-lap" for e in checks):
        errors.append("no check-lap: laps are not counted")
    else:
        routes = [way]
        for i, x in enumerate(after):
            for b in x[1:]:
                r, k = [], 0
                while True:
                    r.append(k)
                    k = b if k == i else first[k]
                    if k == 0 or len(r) > n:
                        break
                routes.append(r)
        change = [ids(e, "other-ids") for e in checks]
        ways = [(r, change, (0.02, 0.5, 0.98), longest) for r in routes]
        if backwards:       # the game turns the dependencies around
            turned_ = [[i for i, x in enumerate(change) if k in x] for k in range(len(checks))]
            ways += [(r[::-1], turned_, (0.98, 0.5, 0.02), longest.max() - longest) for r in routes]
        for number, (r, change, parts, done) in enumerate(ways):
            for lateral in (-0.95, 0.0, 0.95):
                active = [e.get("active", "true" if e.tag == "check-lap" or e.get("kind") == "lap" else "false")
                          .lower() in ("true", "y", "1") for e in checks]
                laps, old = 0, None
                for i in r * 3 + r[:2]:
                    for f in parts:
                        a = quads[i, 0] * (1 - f) + quads[i, 3] * f
                        b = quads[i, 1] * (1 - f) + quads[i, 2] * f
                        x = (a + b) / 2 + (b - a) / 2 * lateral + normal[i] * 0.4
                        for k, e in enumerate(checks):
                            if not active[k]:
                                continue
                            if e.tag == "check-lap":
                                go = done[i] < 0.1 * longest.max()
                            else:
                                go = old is not None and k in lines and lines[k].crossed(old, x)
                            if go:
                                laps += e.get("kind") == "lap"
                                for m in change[k]:
                                    active[m] = True
                                for m in set(ids(e, "same-group")) | {k}:
                                    active[m] = False
                        old = x
                if laps != 4:       # at the start, and after each of three laps
                    errors.append(f"way {number % len(routes)}{' backwards' if number >= len(routes) else ''}, "
                                  f"{lateral:+.2f} of half the width: {laps - 1} of 3 laps counted")
        facts.append(f"{len(lines)} check lines, {len(ways)} ways tested")
        # Karts also drive beside the road, up to the walls
        for k, line in lines.items():
            half, to = np.linalg.norm(line.d) / 2, unit(line.d)
            foot = line.middle + unit(line.up) * 0.6
            for name, way_ in (("left", -to), ("right", to)):
                wall = float(solid_.cast(foot, foot + way_ * 40)[0][0]) * 40
                beside = foot + way_ * (half + 0.7)
                ground_, i = solid_.cast(beside, beside - unit(line.up) * 2.5)
                free = np.isfinite(ground_[0]) and "reset" not in materials.get(names[i[0]], {})
                if wall > half + 0.5 and free:
                    errors.append(f"karts can pass on the {name} of check line {k}, which ends {half:.1f} m from the middle "
                                  f"at {fmt(line.middle, 0)}" + (f", the wall is at {wall:.1f} m" if np.isfinite(wall) else ""))

    # ---- things on the road ----
    starts = sorted((int(e.get("position", 0)), [float(e.get(k)) for k in "xyz"], float(e.get("h", 0)))
                    for e in scene.findall("start"))
    grids = {"": [(x, h) for _, x, h in starts]}
    if starts and backwards:
        errors.append("with <start> the karts stand the wrong way round in a reverse race, use start_grid")
    if not starts:
        grids[""] = _default_starts(scene.find("default-start"), quads, before, True)
        if backwards:
            grids[" backwards"] = _default_starts(scene.find("default-start"), quads, after, False)
    for name, places in grids.items():
        if len(places) < 12:
            errors.append(f"only {len(places)} start positions, 12 are needed")
        x = np.array([p[0] for p in places])
        d = np.linalg.norm(x[:, None] - x[None], axis=2) + np.eye(len(x)) * 99
        facts.append(f"{len(x)} start positions{name}, {d.min():.1f} m apart")
        if d.min() < 2.4:
            errors.append(f"start positions{name} are only {d.min():.1f} m apart")
        for side in (-0.8, 0.8):
            down, _ = solid_.cast(x + [side, 0.5, 0], x + [side, -1.5, 0])
            if not np.isfinite(down).all():
                errors.append(f"start positions{name} without road below them")
                break
        for k, (s, h) in enumerate(places):
            i = int(np.argmin(np.linalg.norm(c - s, axis=1)))
            turn = abs((h - heading(ahead[i]) + (0 if name else 180)) % 360 - 180)
            if not name and longest[i] < lap * 0.5:
                errors.append(f"start position {k} is in front of the lap line")
            if turn > 20:
                errors.append(f"start position {k}{name} looks {turn:.0f} degrees away from the road")
            if normal[i, 1] < 0.985:
                errors.append(f"start position {k}{name} isn't level")
    items = [e for e in scene if e.tag in ("item", "banana", "small-nitro", "big-nitro")]
    if items:
        x = np.array([[float(e.get(k)) for k in "xyz"] if e.get("x") else
                      [float(v) for v in e.get("xyz").split()] for e in items])
        u = unit(np.array([[float(v) for v in e.get("surface-normal", "0 1 0").split()] for e in items]))
        down, _ = solid_.cast(x + u * 0.3, x - u * 2.0)
        bad = np.flatnonzero(~np.isfinite(down))
        if len(bad):
            errors.append(f"{len(bad)} items without road below them, first at {fmt(x[bad[0]], 1)}")
        facts.append(f"{len(items)} items")
    lights = len(scene.findall("light"))
    if lights > 32:
        facts.append(f"{lights} lights, of which the 32 nearest are drawn")

    # ---- files ----
    present = {f.name.lower(): f for f in folder.iterdir() if f.is_file()}
    shared = {f.name.lower() for d in (ROOT / "stk-assets" / "textures", ROOT / "data" / "gfx")
              for f in d.glob("**/*") if f.is_file()}
    used, vertices, triangles = set(), 0, 0
    for e in scene.iter():
        for k in ("model", "texture", "sound", "kind"):
            if e.get(k) and (k != "kind" or e.tag == "particle-emitter"):
                used |= {x.lower() for x in e.get(k).split()} if k == "texture" else {e.get(k).lower()}
    textures = {}
    for name in [x for x in used if x.endswith(".spm")]:
        if name not in present:
            errors.append(f"{name} is missing")
            continue
        for texture, p2, n2, uv, t in read_spm(present[name]):
            textures.setdefault(texture.lower(), name)
            vertices, triangles = vertices + len(p2), triangles + len(t)
            if not np.isfinite(p2).all() or t.max() >= len(p2):
                errors.append(f"{name} is damaged")
            if np.abs(uv).max() > 16:
                notes.append(f"{name}: picture coordinates up to {np.abs(uv).max():.0f} are stored imprecisely "
                             "(more than 16)")
            face = np.cross(p2[t[:, 1]] - p2[t[:, 0]], p2[t[:, 2]] - p2[t[:, 0]])
            against = (dot(face, n2[t].mean(1)) < -1e-9).mean()
            if against > 0.02:
                notes.append(f"{name}: {against:.0%} of the triangles look away from their normals")
    wanted = set(textures) - {""}
    for name, a in materials.items():
        wanted.add(name)
        wanted |= {v.lower() for k, v in a.items()
                   if k in ("gloss-map", "normal-map", "mask", "colorization-mask", "uv-two-tex") or
                   k.startswith("tex-layer")}
    used |= wanted
    for name in sorted(wanted):
        if name not in present and name not in shared:
            errors.append(f"texture {name} is missing" + (f", used by {textures[name]}" if name in textures else ""))
    for name in sorted(textures):
        if name and name not in materials and name in present:
            notes.append(f"{name} has no entry in materials.xml, so it is solid and a collision")
    info = ET.parse(folder / "track.xml").getroot()
    used.add(info.get("screenshot", "").lower())
    if info.get("screenshot", "").lower() not in present:
        errors.append("the screenshot is missing")
    for m in info.get("music", "").split():
        if not (MUSIC / m).exists() and m.lower() not in present:
            errors.append(f"music {m} not found")
    if not any(x.startswith("licen") for x in present):
        errors.append("licenses.txt is missing")
    extra = [x for x in present if x.endswith((".spm", ".png", ".jpg")) and x not in used]
    if extra:
        notes.append(f"unused files: {', '.join(extra[:8])}")
    size = sum(f.stat().st_size for f in folder.rglob("*") if f.is_file()) / 1e6
    facts.append(f"{size:.1f} MB, {triangles} triangles and {vertices} vertices in the files")
    if size > MAX_FOLDER_MB:
        errors.append(f"the folder has {size:.0f} MB, more than {MAX_FOLDER_MB:.0f}")
    return _report(folder, errors, notes, facts, quiet)


def _default_starts(e, quads, before, forwards, karts=12):
    """As DriveGraph::setDefaultStartPositions."""
    get = lambda k, d: float(e.get(k, d)) if e is not None else d
    step, across = get("forwards-distance", 1.5), get("sidewards-distance", 3.0)
    columns, lift = int(get("karts-per-row", 2)), get("upwards-distance", 0.1)
    limit = 0.5 * (columns - 0.5) * across
    x, row, far = -limit + across * 0.5, 0, 0.75 + step
    out, k = [], before[0][0] if forwards else 0
    for _ in range(karts):
        while True:
            a, b = quads[k, 2:].mean(0), quads[k, :2].mean(0)
            right = unit(quads[k, 2] - quads[k, 3])
            if not forwards:
                a, b, right = b, a, unit(quads[k, 0] - quads[k, 1])
            length = np.linalg.norm(b - a)
            if far <= length:
                break
            far, k = far - length, before[k][0]
        out.append((a + (b - a) / length * far + right * x + Y * lift, heading(a - b)))
        if x >= limit - across * 0.5:
            x, row = -limit, row + 1
            x += across * 0.5 if row % 2 == 0 else 0
        else:
            x += across
        far += step
    return out


def _side(p, a, b):
    return (b[..., 0] - a[..., 0]) * (p[..., 2] - a[..., 2]) - (b[..., 2] - a[..., 2]) * (p[..., 0] - a[..., 0])


def _inside(quad, points):
    """From above, as Quad::pointInside."""
    s = np.stack([_side(points, quad[k], quad[(k + 1) % 4]) for k in range(4)], 1)
    return (s >= 0).all(1) | (s <= 0).all(1)


def _inside_3d(quad, normal, x):
    s = [float(dot(np.cross(quad[(k + 1) % 4] - quad[k], x - quad[k]), normal)) for k in range(4)]
    return all(v >= 0 for v in s) or all(v <= 0 for v in s)


def _report(folder, errors, notes, facts, quiet):
    if not quiet:
        print(f"--- {Path(folder).name}")
        for title, lines in (("", facts), ("note: ", notes), ("ERROR: ", errors)):
            for line in lines:
                print(f"{title}{line}")
        print(f"{len(errors)} errors, {len(notes)} notes")
    return errors


def picture(folder, out=None, eye=None, target=None, width=1280, height=720, fov=60.0):
    """A quick picture of a track without the game, for a look at shapes and from
    above. Light, glass and fog are only roughly right, and moving objects are
    where they start. Faces that are seen from behind are left out, as in the game."""
    from PIL import Image
    folder = Path(folder)
    scene, materials = ET.parse(folder / "scene.xml").getroot(), load_materials(folder)
    parts, pictures, look = [], [], {}
    for e in list(scene.find("track")) + [x for x in scene.findall("object") if x.get("model")]:
        path = folder / e.get("model", "")
        if e.get("interaction") == "physics-only" or not path.is_file():
            continue
        r, xyz = _placed(e)
        for texture, p, n, uv, t in read_spm(path):
            key = texture.lower()
            if key not in look:
                file = folder / texture
                image = np.asarray(Image.open(file).convert("RGBA"), float) / 255 \
                    if texture and file.exists() else np.ones((1, 1, 4))
                m = materials.get(key, {})
                look[key] = len(pictures)
                pictures.append((image, m.get("shader", "solid"),
                                 m.get("backface-culling", "Y").upper() != "N"))
            parts.append(((p @ r.T + xyz)[t], (n @ r.T)[t].mean(1), uv[t],
                          np.full(len(t), look[key])))
    tri, normal, uv, which = (np.concatenate(x) for x in zip(*parts))
    k = width / 2 / math.tan(math.radians(fov) / 2)
    if eye is None:         # from above, so that the whole road is in the picture
        road = load_graph(folder)[0].reshape(-1, 3)
        target = (road.min(0) + road.max(0)) / 2 if target is None else np.asarray(target, float)
        for reach in 20 * 1.1 ** np.arange(60):
            eye = target + np.array([0, 0.8, -0.6]) * reach
            q = (road - eye) @ basis(target - eye)
            if (q[:, 2] > 1).all() and (np.abs(q[:, 0] / q[:, 2]) * k < width * 0.47).all() and \
                    (np.abs(q[:, 1] / q[:, 2]) * k < height * 0.47).all():
                break
    eye = np.asarray(eye, float)
    target = eye + [0, 0, 1] if target is None else np.asarray(target, float)
    view = basis(target - eye, Y if abs(unit(target - eye)[1]) < 0.999 else [0, 0, 1.0])
    q = (tri - eye) @ view
    z = q[..., 2]
    sun = scene.find("sun")
    sun = unit([float(x) for x in sun.get("xyz").split()]) if sun is not None else Y
    order = np.array([0 if pictures[i][1] in ("solid", "unlit", "alphatest", "normalmap") else 1
                      for i in range(len(pictures))])
    image, depth = np.full((height, width, 3), (0.55, 0.65, 0.8)), np.full((height, width), np.inf)
    use = (z > 0.3).all(1)
    zs = np.maximum(z, 1e-6)
    x, y = width / 2 + q[..., 0] / zs * k, height / 2 - q[..., 1] / zs * k
    use &= (x.max(1) > 0) & (x.min(1) < width) & (y.max(1) > 0) & (y.min(1) < height)
    area = (x[:, 1] - x[:, 0]) * (y[:, 2] - y[:, 0]) - (x[:, 2] - x[:, 0]) * (y[:, 1] - y[:, 0])
    culled = np.array([p[2] for p in pictures])[which]
    use &= np.where(culled, area > 1e-9, np.abs(area) > 1e-9)
    light = 0.45 + 0.75 * np.clip(dot(unit(normal), sun), 0, 1)
    index = np.flatnonzero(use)
    index = index[np.lexsort((-z[index].mean(1), order[which[index]]))]
    for i in index:
        x0, x1 = max(0, int(x[i].min())), min(width - 1, int(x[i].max()) + 1)
        y0, y1 = max(0, int(y[i].min())), min(height - 1, int(y[i].max()) + 1)
        px, py = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        (ax, bx, cx), (ay, by, cy) = x[i], y[i]
        v = ((px - ax) * (cy - ay) - (cx - ax) * (py - ay)) / area[i]
        w = ((bx - ax) * (py - ay) - (px - ax) * (by - ay)) / area[i]
        a = 1 - v - w
        near = a / z[i, 0] + v / z[i, 1] + w / z[i, 2]
        with np.errstate(divide="ignore"):
            far = 1 / near
        ok = (a >= 0) & (v >= 0) & (w >= 0) & (far < depth[y0:y1 + 1, x0:x1 + 1])
        if not ok.any():
            continue
        far = far[ok]
        t = ((a[ok] / z[i, 0])[:, None] * uv[i, 0] + (v[ok] / z[i, 1])[:, None] * uv[i, 1] +
             (w[ok] / z[i, 2])[:, None] * uv[i, 2]) * far[:, None]
        texture, shader, _ = pictures[which[i]]
        h, b = texture.shape[:2]
        color = texture[(t[:, 1] * h).astype(int) % h, (t[:, 0] * b).astype(int) % b]
        rows, columns = np.nonzero(ok)
        rows, columns = rows + y0, columns + x0
        if shader == "alphatest":
            solid_ = color[:, 3] > 0.5
            rows, columns, color, far = rows[solid_], columns[solid_], color[solid_], far[solid_]
        c = color[:, :3] * (light[i] if shader not in ("unlit", "additive") else 1.0)
        if shader == "additive":
            image[rows, columns] += c
        elif shader == "alphablend":
            image[rows, columns] += (c - image[rows, columns]) * color[:, 3:]
        else:
            image[rows, columns], depth[rows, columns] = c, far
    if out:
        write_picture(out, image)
    return np.clip(image, 0, 1)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    v = commands.add_parser("validate", help="check track folders")
    v.add_argument("folder", nargs="+")
    g = commands.add_parser("glb", help="convert a model")
    g.add_argument("file")
    g.add_argument("folder")
    g.add_argument("name")
    g.add_argument("--size", type=float, default=2.0)
    g.add_argument("--axis", default="max")
    g.add_argument("--turn", type=float, default=0.0)
    g.add_argument("--polygons", type=int)
    g.add_argument("--picture", type=int, default=512)
    g.add_argument("--origin", default="ground")
    s = commands.add_parser("picture", help="draw a track without the game")
    s.add_argument("folder")
    s.add_argument("out")
    s.add_argument("--eye", type=float, nargs=3)
    s.add_argument("--target", type=float, nargs=3)
    s.add_argument("--fov", type=float, default=60.0)
    a = parser.parse_args()
    if a.command == "picture":
        picture(a.folder, a.out, a.eye, a.target, fov=a.fov)
        return
    if a.command == "validate":
        sys.exit(1 if sum(len(validate(f)) for f in a.folder) else 0)
    Path(a.folder).mkdir(parents=True, exist_ok=True)
    mesh = glb_to_spm(a.file, a.folder, a.name, size=a.size, axis=a.axis, turn=a.turn,
                      polygons=a.polygons, picture_size=a.picture, origin=a.origin)
    low, high = mesh.bounds()
    print(f"{a.name}.spm: {mesh.triangles} triangles, {len(mesh.data[0])} vertices, "
          f"{fmt(high - low, 2)} m (x y z)")


if __name__ == "__main__":
    main()
