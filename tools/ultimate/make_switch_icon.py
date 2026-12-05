"""The NRO's Home Menu / hbmenu icon (ultimate/app/icon/switch_icon.jpg), drawn here from nothing: a night skyline and
the project's name, no game art. The Switch wants a 256x256 baseline JPEG (hbmenu and forwarder makers read the NRO's
ASET icon); without THEFT4_SWITCH_ICON the build used libnx's default "?" icon, so a forwarder made from the NRO had
no picture of its own. Re-run after changing the design: python tools/ultimate/make_switch_icon.py"""
import os, random
from PIL import Image, ImageDraw, ImageFont

S = 256
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'ultimate', 'app', 'icon', 'switch_icon.jpg')
FONTS = r'C:\Windows\Fonts'


def font(name, size):
    return ImageFont.truetype(os.path.join(FONTS, name), size)


img = Image.new('RGB', (S, S))
px = img.load()
for y in range(S):  # night sky: navy at the top, a warm city glow at the horizon
    t = y / (S - 1)
    r, g, b = (int(12 + 150 * t ** 2.2), int(14 + 60 * t ** 2.2), int(40 + 20 * t))
    for x in range(S):
        px[x, y] = (r, g, b)
d = ImageDraw.Draw(img)
rnd = random.Random(4)  # fixed seed: the same icon at every run
x = -4
while x < S:  # skyline with lit windows
    w = rnd.randint(14, 34)
    h = rnd.randint(50, 125)
    top = S - h
    d.rectangle([x, top, x + w, S], fill=(10, 10, 18))
    for wy in range(top + 6, S - 4, 7):
        for wx in range(x + 3, x + w - 3, 5):
            if rnd.random() < 0.28:
                d.rectangle([wx, wy, wx + 1, wy + 2], fill=(255, 196, 90))
    x += w + rnd.randint(1, 4)


def centred(text, f, y, fill, stroke=0):
    w = d.textlength(text, font=f)
    d.text(((S - w) / 2, y), text, font=f, fill=fill, stroke_width=stroke, stroke_fill=(0, 0, 0))


centred('BIG THEFT', font('impact.ttf', 50), 18, (245, 245, 245), 3)
centred('NX 4', font('impact.ttf', 92), 66, (255, 176, 40), 4)
centred('SWITCH PORT', font('bahnschrift.ttf', 17), 228, (235, 235, 235), 2)
img.save(OUT, 'JPEG', quality=92, progressive=False, optimize=False)
check = Image.open(OUT)
assert check.size == (S, S) and check.format == 'JPEG' and not check.info.get('progressive'), check.info
print(os.path.normpath(OUT), os.path.getsize(OUT), 'bytes')
