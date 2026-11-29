#!/usr/bin/env python3
"""3.0.24-beta.80: src/core/world_ocean.cpp's kOcean from the world map painting (Orbis of Midgard, 1280 x 1024 - the
sheet's own pixels, irowiki.org/w/images/e/e1/Worldmap12.jpg): blurred by 3, a pixel the sea's where its green is over
its red by 10 at a saturation under 0.42, a median of 5, then 320 x 256 cells (4 px) at half their pixels or more.
Usage: world_ocean.py PAINTING.jpg  (prints the byte rows to paste)"""
import colorsys
import sys

from PIL import Image, ImageFilter

src = Image.open(sys.argv[1]).convert('RGB')
im = src.filter(ImageFilter.GaussianBlur(3.0))
w, h = im.size
mask = Image.new('L', (w, h))
px, mp = im.load(), mask.load()
for y in range(h):
    for x in range(w):
        r, g, b = px[x, y]
        _, s, _ = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)
        mp[x, y] = 255 if (g - r >= 10 and s < 0.42) else 0
small = mask.filter(ImageFilter.MedianFilter(5)).resize((320, 256), Image.BOX).load()
bits = [1 if small[x, y] >= 128 else 0 for y in range(256) for x in range(320)]
data = bytes(sum(bits[i + k] << k for k in range(8)) for i in range(0, len(bits), 8))
for i in range(0, len(data), 18):
    print('    ' + ', '.join('0x%02X' % b for b in data[i:i + 18]) + ',')
