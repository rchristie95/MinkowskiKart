#!/usr/bin/env python3
"""Join Newton's two Meshy textures: driver left, kart right (needs Pillow).

The game's lighting turns the darkest tones into solid black, so the shadows
are lifted, which keeps the coat, the tyres and the steering wheel readable.
"""
from pathlib import Path

import numpy as np
from PIL import Image

SOURCE = Path(__file__).resolve().parents[1] / "kart-sources" / "newton"
SIZE = 1024


def main():
    out = Image.new("RGB", (2 * SIZE, SIZE))
    for i, name in enumerate(("driver", "kart")):
        image = Image.open(SOURCE / "meshy" / f"{name}_base_color.png")
        out.paste(image.convert("RGB").resize((SIZE, SIZE), Image.LANCZOS),
                  (i * SIZE, 0))
    pixels = np.asarray(out).astype(float)
    # Pale planks become honey pine, with their grain
    kart = pixels[:, SIZE:]
    r, g, b = kart[..., 0], kart[..., 1], kart[..., 2]
    wood = np.clip((r / (b + 1) - 1.18) / 0.15, 0, 1) * np.clip(
        (r - 120) / 50, 0, 1) * (g > 1.05 * b)
    middle = np.median(kart[wood > 0.9], 0)
    honey = kart * (np.array([212, 168, 116]) / middle)
    kart += (honey - kart) * wood[..., None]
    print("wood", middle.round(), "part of the texture", wood.mean().round(2))
    light = pixels.max(2, keepdims=True)
    dark = np.clip(1 - light / 120, 0, 1)
    pixels = pixels * (1 + 0.9 * dark) + 22 * dark
    (SOURCE / "export").mkdir(exist_ok=True)
    Image.fromarray(pixels.clip(0, 255).astype("uint8")).save(
        SOURCE / "export" / "newton.png", optimize=True)


main()
