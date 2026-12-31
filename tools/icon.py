"""Draws win/mmbasic.ico: MMBasic's prompt on a dark screen."""
from PIL import Image, ImageDraw
import os
S = 1024; im = Image.new("RGBA", (S, S), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
d.rounded_rectangle((40, 40, S - 40, S - 40), 190, fill=(12, 30, 74, 255), outline=(92, 160, 255, 255), width=44)
d.line([(270, 330), (500, 512), (270, 694)], fill=(120, 255, 140, 255), width=110, joint="curve")
for p in ((270, 330), (270, 694)): d.ellipse((p[0] - 55, p[1] - 55, p[0] + 55, p[1] + 55), fill=(120, 255, 140, 255))
d.rounded_rectangle((570, 610, 800, 720), 30, fill=(255, 255, 255, 255))
im.save(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "win", "mmbasic.ico"), sizes=[(n, n) for n in (16, 20, 24, 32, 40, 48, 64, 128, 256)])
