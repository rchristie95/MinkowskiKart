"""Makes stk-assets/textures/zipper_belt.png, the surface of the moving belts of zipper pads.

  python BlenderConversionScripts/generate_zipper_belt_texture.py

One tile is one lane wide and 4 m long, see ZipperBelts::createNode. The belt moves towards the bottom
of the picture. There are only two segments, because a pattern that moves by more than half of its
period between two frames seems to run backwards. The ribs are parallel to the movement for the same
reason. zipper_belt.frag makes everything that is mostly red glow.
"""
import os
import numpy as np
from PIL import Image

WIDTH, HEIGHT, SCALE = 256, 256, 4
AMBER, DARK_AMBER = np.array([255, 150, 28.0]), np.array([176, 88, 20.0])
RUBBER, GROOVE, SEAM = np.array([44, 47, 54.0]), np.array([27, 29, 34.0]), np.array([10, 11, 13.0])

w, h = WIDTH * SCALE, HEIGHT * SCALE
x = np.abs((np.arange(w) + 0.5) / w * 2.0 - 1.0)[None, :].repeat(h, 0)    # 0 in the middle, 1 at the side
y = ((np.arange(h) + 0.5) / h)[:, None].repeat(w, 1)
picture = np.empty((h, w, 3))
picture[:] = RUBBER
ribs = (np.arange(w) * 32 // w) % 2 == 1
picture[:, ribs] = GROOVE

def arrow(tip, thickness, half_width, slope, color):
    """An arrow head with its tip at y = tip, that points down."""
    behind = tip - slope * x - y
    picture[(behind > 0.0) & (behind < thickness) & (x < half_width)] = color

arrow(0.47, 0.15, 0.74, 0.42, AMBER)
arrow(0.95, 0.06, 0.50, 0.42, DARK_AMBER)
picture[np.abs((y * 2.0 + 0.5) % 1.0 - 0.5) < 0.02] = SEAM

image = Image.fromarray(picture.astype(np.uint8)).resize((WIDTH, HEIGHT), Image.BOX)
image.save(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../stk-assets/textures/zipper_belt.png"), optimize=True)
