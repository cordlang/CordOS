"""Render deterministic RGB888 wallpaper at build time, without guest RAM allocations."""
from math import sin, cos
from PIL import Image, ImageDraw, ImageFilter
import sys

night = sys.argv[1] == "dark"
w, h = 1920, 1080
sky, horizon, glow, layers = (
    ("111b2b", "657392", "f1b77d", ["525f7a", "384966", "24344e", "121e32"])
    if night else
    ("ebedf5", "fff5ed", "ffd9ad", ["d4d8e9", "bdc9df", "a8b9d7", "879cbd"])
)
def rgb(code):
    return tuple(bytes.fromhex(code))

def blend(a, b, weight):
    return tuple(round(x + (y-x)*weight) for x, y in zip(rgb(a), rgb(b)))

im = Image.new("RGB", (w, h))
pen = ImageDraw.Draw(im)
for y in range(h):
    pen.line((0, y, w, y), blend(sky, horizon, min(1, y/840)**2))
mask = Image.new("L", im.size)
ImageDraw.Draw(mask).ellipse((-110, 735, 420, 865), fill=240)
im.paste(rgb(glow), (0, 0, w, h), mask.filter(ImageFilter.GaussianBlur(70)))
pen = ImageDraw.Draw(im)
for i, color in enumerate(layers):
    for x in range(w):
        phase = x / 240 + 2.4*i
        ridge = 796 + 57*i + 42*sin(phase) + 16*cos(phase*1.8)
        ridge += (3-i)*(sin(x/41+i)*2 + cos(x/17))
        pen.line((x, int(ridge), x, h), rgb(color))
with open(sys.argv[2], "wb") as output:
    output.write(im.filter(ImageFilter.GaussianBlur(1.2)).tobytes())
