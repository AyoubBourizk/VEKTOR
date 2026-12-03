"""
Concept render: the real robot photo with a designed body shell painted over it.

    python tools/concept_shell.py

The shell hides the wiring but keeps the HC-SR04 head free: the head sits on a
turret ring in a lowered centre hood, and the side pods stay below the head,
so the servo can sweep the full 0-180 degrees.

Input : docs/images/original/robot-front.jpg
Output: docs/images/robot-concept.jpg, docs/images/robot-before-after.jpg
"""
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "docs" / "images" / "original" / "robot-front.jpg"
OUT = ROOT / "docs" / "images"

SS = 2                      # supersampling for smooth edges
CYAN = (0, 220, 255)
BODY_TOP = (118, 132, 154)
BODY_BOTTOM = (28, 33, 42)

# --- Shape definition (original photo coordinates, 960x1280) -----------------
# Upper body: two pods + lowered centre hood, sitting on the top plate (y ~ 700).
BODY = [
    (70, 705), (76, 668), (96, 618), (132, 566), (186, 506), (246, 458), (310, 438),
    (388, 436), (398, 500), (404, 560), (412, 590), (480, 594), (548, 590), (556, 560),
    (562, 500), (572, 436), (660, 436), (736, 448), (800, 486), (852, 522), (892, 572),
    (916, 626), (928, 676), (931, 705),
]
TURRET = (480, 593, 112, 19)          # centre x, y, radius x, radius y
# Front bumper (below the top plate), with windows for the 4 headlights.
BUMPER = [(150, 734), (850, 734), (848, 806), (786, 812), (778, 878), (222, 878), (214, 812), (152, 806)]
LIGHT_WINDOWS = [(158, 736, 348, 806), (630, 736, 834, 806)]
GRILLE = (372, 820, 608, 866)


def catmull_rom(points, samples=10, closed=False):
    """Smooth a polyline through its points."""
    pts = list(points)
    if closed:
        pts = [pts[-1]] + pts + pts[:2]
    else:
        pts = [pts[0]] + pts + [pts[-1]]
    out = []
    for i in range(1, len(pts) - 2):
        p0, p1, p2, p3 = pts[i - 1], pts[i], pts[i + 1], pts[i + 2]
        for s in range(samples):
            t = s / samples
            t2, t3 = t * t, t * t * t
            out.append(tuple(
                0.5 * ((2 * p1[k]) + (-p0[k] + p2[k]) * t + (2 * p0[k] - 5 * p1[k] + 4 * p2[k] - p3[k]) * t2
                       + (-p0[k] + 3 * p1[k] - 3 * p2[k] + p3[k]) * t3)
                for k in (0, 1)))
    out.append(pts[-2])
    return out


def scaled(points):
    return [(x * SS, y * SS) for x, y in points]


def poly_mask(size, points, blur=0):
    m = Image.new("L", size, 0)
    ImageDraw.Draw(m).polygon(scaled(points), fill=255)
    return m.filter(ImageFilter.GaussianBlur(blur)) if blur else m


def vertical_gradient(size, top, bottom, y0, y1):
    w, h = size
    g = Image.new("RGB", (1, h))
    for y in range(h):
        t = min(1, max(0, (y / SS - y0) / (y1 - y0)))
        g.putpixel((0, y), tuple(int(top[k] + (bottom[k] - top[k]) * t) for k in range(3)))
    return g.resize((w, h))


def bracket_mask(photo):
    """The blue sensor bracket (+ sensor), row-filled, above the hood line."""
    hsv = photo.convert("HSV")
    w, h = photo.size
    m = Image.new("L", (w, h), 0)
    px, mp = hsv.load(), m.load()
    for y in range(238, 597):
        # below the sensor head only the narrow stem belongs to the bracket
        # (a blue Bluetooth module sits right behind it)
        x0, x1 = (300, 662) if y < 458 else (412, 566)
        xs = [x for x in range(x0, x1) if 145 <= px[x, y][0] <= 180 and px[x, y][1] > 110 and px[x, y][2] > 70]
        if len(xs) > 6:
            for x in range(min(xs), max(xs) + 1):
                mp[x, y] = 255
    return m.filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.GaussianBlur(1.2))


def render():
    photo = Image.open(SRC).convert("RGB")
    W, H = photo.size
    big = (W * SS, H * SS)
    canvas = photo.resize(big, Image.LANCZOS).convert("RGBA")

    body_pts = catmull_rom(BODY, closed=False)
    body_mask = poly_mask(big, body_pts)

    # soft contact shadow on the plate
    shadow = Image.new("RGBA", big, (0, 0, 0, 0))
    sh = poly_mask(big, [(x, y + 10) for x, y in body_pts], blur=14 * SS)
    shadow.putalpha(sh.point(lambda v: int(v * 0.55)))
    canvas.alpha_composite(shadow)

    # body paint: gradient + glossy highlight band near the top edge
    paint = vertical_gradient(big, BODY_TOP, BODY_BOTTOM, 450, 705).convert("RGBA")
    inner = body_mask.filter(ImageFilter.MinFilter(9 * SS + 1))
    rim = ImageChops.subtract(body_mask, inner).filter(ImageFilter.GaussianBlur(3 * SS))
    hi = Image.new("RGBA", big, (230, 240, 255, 0))
    hi.putalpha(rim.point(lambda v: int(v * 0.55)))
    paint.alpha_composite(hi)
    # specular streak on each pod
    streak = Image.new("L", big, 0)
    sd = ImageDraw.Draw(streak)
    sd.line(scaled([(150, 560), (220, 500), (300, 476), (370, 472)]), fill=150, width=7 * SS, joint="curve")
    sd.line(scaled([(590, 472), (680, 474), (770, 492), (850, 545)]), fill=150, width=7 * SS, joint="curve")
    streak = ImageChops.multiply(streak.filter(ImageFilter.GaussianBlur(5 * SS)), inner)
    white = Image.new("RGBA", big, (255, 255, 255, 0))
    white.putalpha(streak.point(lambda v: int(v * 0.45)))
    paint.alpha_composite(white)

    # vents on the pods
    vd = ImageDraw.Draw(paint)
    for i in range(4):
        x = 214 + i * 34
        vd.rounded_rectangle(scaled([(x, 560 - i * 6), (x + 18, 612 - i * 6)]), 8 * SS, fill=(10, 12, 16, 255))
        x2 = 746 - i * 34
        vd.rounded_rectangle(scaled([(x2 - 18, 560 - i * 6), (x2, 612 - i * 6)]), 8 * SS, fill=(10, 12, 16, 255))

    # roundness: darken toward the left / right ends
    side = Image.new("L", (W, 1))
    for x in range(W):
        t = abs(x - W / 2) / (W / 2)
        side.putpixel((x, 0), int(170 * max(0.0, t - 0.35) / 0.65))
    side = side.resize(big)
    dark = Image.new("RGBA", big, (8, 10, 14, 0))
    dark.putalpha(side)
    paint.alpha_composite(dark)

    body_layer = Image.new("RGBA", big, (0, 0, 0, 0))
    body_layer.paste(paint, (0, 0), body_mask)
    canvas.alpha_composite(body_layer)

    # cyan accent lines (shoulder line) with glow
    accent = Image.new("RGBA", big, (0, 0, 0, 0))
    ad = ImageDraw.Draw(accent)
    left = catmull_rom([(92, 664), (180, 640), (300, 622), (384, 610)])
    right = catmull_rom([(576, 610), (660, 622), (780, 640), (908, 664)])
    for line in (left, right):
        ad.line(scaled(line), fill=CYAN + (255,), width=3 * SS, joint="curve")
    glow = accent.filter(ImageFilter.GaussianBlur(5 * SS))
    canvas.alpha_composite(glow)
    canvas.alpha_composite(accent)

    # dark recess between the pods (the turret well seen from the front)
    rec = Image.new("RGBA", big, (0, 0, 0, 0))
    rpaint = vertical_gradient(big, (4, 5, 7), (24, 28, 36), 440, 600).convert("RGBA")
    rmask = poly_mask(big, [(384, 436), (394, 520), (402, 597), (558, 597), (566, 520), (576, 436)])
    rec.paste(rpaint, (0, 0), rmask)
    canvas.alpha_composite(rec)

    # turret well (dark) + glowing ring, behind the sensor stem
    cx, cy, rx, ry = TURRET
    tl = Image.new("RGBA", big, (0, 0, 0, 0))
    td = ImageDraw.Draw(tl)
    td.ellipse(scaled([(cx - rx, cy - ry), (cx + rx, cy + ry)]), fill=(6, 8, 10, 255))
    ring = Image.new("RGBA", big, (0, 0, 0, 0))
    ImageDraw.Draw(ring).ellipse(scaled([(cx - rx, cy - ry), (cx + rx, cy + ry)]), outline=CYAN + (255,), width=3 * SS)
    canvas.alpha_composite(tl)
    canvas.alpha_composite(ring.filter(ImageFilter.GaussianBlur(4 * SS)))
    canvas.alpha_composite(ring)

    # sensor bracket back on top (it rises out of the turret)
    bm = bracket_mask(photo).resize(big, Image.LANCZOS)
    bracket = photo.resize(big, Image.LANCZOS).convert("RGBA")
    bracket.putalpha(bm)
    canvas.alpha_composite(bracket)

    # front lip of the turret ring over the stem
    lip = Image.new("RGBA", big, (0, 0, 0, 0))
    ld = ImageDraw.Draw(lip)
    box = scaled([(cx - rx, cy - ry), (cx + rx, cy + ry)])
    ld.arc(box, 0, 180, fill=(40, 46, 56, 255), width=7 * SS)
    ld.arc(box, 0, 180, fill=CYAN + (255,), width=3 * SS)
    canvas.alpha_composite(lip.filter(ImageFilter.GaussianBlur(3 * SS)))
    canvas.alpha_composite(lip)

    # front bumper with headlight windows and a grille
    bumper_mask = poly_mask(big, catmull_rom(BUMPER, samples=4, closed=True))
    win = Image.new("L", big, 0)
    wd = ImageDraw.Draw(win)
    for box in LIGHT_WINDOWS:
        wd.rounded_rectangle(scaled([box[:2], box[2:]]), 22 * SS, fill=255)
    bumper_mask = ImageChops.subtract(bumper_mask, win)
    bpaint = vertical_gradient(big, (96, 108, 128), (24, 28, 36), 734, 878).convert("RGBA")
    gd = ImageDraw.Draw(bpaint)
    x0, y0, x1, y1 = GRILLE
    gd.rounded_rectangle(scaled([(x0, y0), (x1, y1)]), 14 * SS, fill=(8, 9, 12, 255))
    for y in range(y0 + 9, y1 - 4, 9):
        gd.line(scaled([(x0 + 12, y), (x1 - 12, y)]), fill=(48, 54, 64, 255), width=2 * SS)
    bl = Image.new("RGBA", big, (0, 0, 0, 0))
    bl.paste(bpaint, (0, 0), bumper_mask)
    canvas.alpha_composite(bl)
    # window rims
    rims = Image.new("RGBA", big, (0, 0, 0, 0))
    rd = ImageDraw.Draw(rims)
    for box in LIGHT_WINDOWS:
        rd.rounded_rectangle(scaled([box[:2], box[2:]]), 22 * SS, outline=CYAN + (255,), width=2 * SS)
    canvas.alpha_composite(rims.filter(ImageFilter.GaussianBlur(3 * SS)))
    canvas.alpha_composite(rims)

    # body outline for definition
    ol = Image.new("RGBA", big, (0, 0, 0, 0))
    ImageDraw.Draw(ol).line(scaled(body_pts), fill=(10, 12, 15, 200), width=2 * SS, joint="curve")
    canvas.alpha_composite(ol)

    return canvas.resize((W, H), Image.LANCZOS).convert("RGB")


def finish(img):
    """Same crop / grading as enhance_photos.py for the front photo."""
    from enhance_photos import enhance
    return enhance(img.crop((40, 190, 920, 1070)))


if __name__ == "__main__":
    import sys
    sys.path.insert(0, str(Path(__file__).parent))
    concept = finish(render())
    concept.save(OUT / "robot-concept.jpg", quality=92, optimize=True)

    before = Image.open(OUT / "robot-front.jpg").convert("RGB")
    size = 640
    pair = Image.new("RGB", (size * 2 + 24, size + 64), (13, 17, 23))
    pair.paste(before.resize((size, size), Image.LANCZOS), (0, 64))
    pair.paste(concept.resize((size, size), Image.LANCZOS), (size + 24, 64))
    d = ImageDraw.Draw(pair)
    try:
        f = ImageFont.truetype("C:/Windows/Fonts/seguisb.ttf", 28)
    except OSError:
        f = ImageFont.load_default()
    d.text((size // 2, 32), "Today", font=f, fill=(220, 230, 240), anchor="mm")
    d.text((size + 24 + size // 2, 32), "Concept shell", font=f, fill=CYAN, anchor="mm")
    pair.save(OUT / "robot-before-after.jpg", quality=90, optimize=True)
    print("done")
