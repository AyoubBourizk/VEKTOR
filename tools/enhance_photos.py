"""
Builds the README images from the original photos.

    python tools/enhance_photos.py

Input : docs/images/original/*.jpg   (untouched originals)
Output: docs/images/robot-front.jpg, robot-scene.jpg, app-screens.png, banner.png

Requires Pillow (pip install pillow). Fonts: Segoe UI (Windows); falls back to
Pillow's default font on other systems.
"""
from pathlib import Path
import math

from PIL import Image, ImageDraw, ImageEnhance, ImageFilter, ImageFont, ImageOps

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "docs" / "images" / "original"
OUT = ROOT / "docs" / "images"

GREEN = (63, 255, 108)
FONT_DIR = Path("C:/Windows/Fonts")


def font(name: str, size: int):
    try:
        return ImageFont.truetype(str(FONT_DIR / name), size)
    except OSError:
        return ImageFont.load_default()


# ---------------------------------------------------------------------------
# Photo enhancement
# ---------------------------------------------------------------------------
def vignette(img: Image.Image, strength: float = 0.35) -> Image.Image:
    """Darken the corners softly."""
    w, h = img.size
    mask = Image.new("L", (w, h), 0)
    px = mask.load()
    cx, cy = w / 2, h / 2
    maxd = math.hypot(cx, cy)
    for y in range(0, h, 2):
        for x in range(0, w, 2):
            d = math.hypot(x - cx, y - cy) / maxd
            v = int(255 * min(1.0, max(0.0, (d - 0.55) / 0.45)) * strength)
            px[x, y] = v
    mask = mask.resize((w // 2, h // 2)).resize((w, h)).filter(ImageFilter.GaussianBlur(25))
    dark = Image.new("RGB", (w, h), (0, 0, 0))
    return Image.composite(dark, img, mask)


def warm(img: Image.Image, amount: float = 0.03) -> Image.Image:
    r, g, b = img.split()
    r = r.point(lambda v: min(255, int(v * (1 + amount))))
    b = b.point(lambda v: int(v * (1 - amount)))
    return Image.merge("RGB", (r, g, b))


def enhance(img: Image.Image) -> Image.Image:
    img = ImageOps.autocontrast(img, cutoff=1)
    img = ImageEnhance.Contrast(img).enhance(1.08)
    img = ImageEnhance.Color(img).enhance(1.18)
    img = ImageEnhance.Brightness(img).enhance(1.02)
    img = warm(img)
    img = img.filter(ImageFilter.UnsharpMask(radius=2, percent=70, threshold=3))
    return vignette(img)


def robot_photos():
    front = Image.open(SRC / "robot-front.jpg").convert("RGB")
    front = front.crop((40, 190, 920, 1070))          # square on the robot
    front = enhance(front)
    front.save(OUT / "robot-front.jpg", quality=90, optimize=True)

    scene = Image.open(SRC / "robot-scene.jpg").convert("RGB")
    scene = scene.crop((95, 560, 895, 1160))           # robot + floor reflection
    scene = enhance(scene)
    scene.save(OUT / "robot-scene.jpg", quality=90, optimize=True)
    return front


# ---------------------------------------------------------------------------
# App screenshots side by side
# ---------------------------------------------------------------------------
def rounded(img: Image.Image, radius: int) -> Image.Image:
    img = img.convert("RGBA")
    mask = Image.new("L", img.size, 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, *img.size), radius, fill=255)
    img.putalpha(mask)
    return img


def app_screens():
    h = 420
    ctrl = Image.open(SRC / "app-control.jpg").convert("RGB")
    voice = Image.open(SRC / "app-voice.jpg").convert("RGB")
    ctrl = ctrl.resize((round(ctrl.width * h / ctrl.height), h), Image.LANCZOS)
    voice = voice.resize((round(voice.width * h / voice.height), h), Image.LANCZOS)
    gap, pad = 28, 16
    W = ctrl.width + voice.width + gap + 2 * pad
    H = h + 2 * pad
    canvas = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    shadow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    sd = ImageDraw.Draw(shadow)
    for x, im in ((pad, ctrl), (pad + ctrl.width + gap, voice)):
        sd.rounded_rectangle((x + 3, pad + 5, x + im.width + 3, pad + h + 5), 22, fill=(0, 0, 0, 90))
    canvas.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(6)))
    canvas.alpha_composite(rounded(ctrl, 22), (pad, pad))
    canvas.alpha_composite(rounded(voice, 22), (pad + ctrl.width + gap, pad))
    canvas.save(OUT / "app-screens.png", optimize=True)


# ---------------------------------------------------------------------------
# README banner (1280x640, also usable as the GitHub social preview)
# ---------------------------------------------------------------------------
def banner(front: Image.Image):
    W, H = 1280, 640
    bg = Image.new("RGB", (W, H))
    d = ImageDraw.Draw(bg)
    for y in range(H):  # vertical gradient
        t = y / H
        d.line([(0, y), (W, y)], fill=(int(4 + 6 * t), int(14 + 14 * t), int(9 + 8 * t)))

    # radar grid
    grid = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    g = ImageDraw.Draw(grid)
    cx, cy = 360, 700
    for r in range(120, 900, 120):
        g.ellipse((cx - r, cy - r, cx + r, cy + r), outline=GREEN + (28,), width=2)
    for a in range(0, 181, 30):
        rad = math.radians(a)
        g.line([(cx, cy), (cx + math.cos(rad) * 900, cy - math.sin(rad) * 900)], fill=GREEN + (22,), width=1)
    # sweep wedge
    g.pieslice((cx - 820, cy - 820, cx + 820, cy + 820), 300, 330, fill=GREEN + (10,))
    # blips
    for bx, by in ((560, 525), (640, 560), (505, 600), (690, 520)):
        g.ellipse((bx - 5, by - 5, bx + 5, by + 5), fill=(255, 80, 80, 200))
    bg = Image.alpha_composite(bg.convert("RGBA"), grid)

    # robot photo on the right, fading into the background
    photo = front.resize((640, 640), Image.LANCZOS).convert("RGBA")
    fade = Image.new("L", (640, 640), 255)
    fd = ImageDraw.Draw(fade)
    for x in range(260):
        fd.line([(x, 0), (x, 640)], fill=int(255 * (x / 260) ** 1.6))
    photo.putalpha(fade)
    bg.alpha_composite(photo, (W - 640, 0))

    # text
    d = ImageDraw.Draw(bg)
    d.text((70, 120), "BLUETOOTH + WI-FI ROBOT CAR", font=font("segoeuib.ttf", 28), fill=GREEN)
    d.text((64, 150), "VEKTOR", font=font("segoeuib.ttf", 100), fill=(255, 255, 255))
    d.text((70, 268), "Arduino Uno  ·  ESP8266  ·  L293D  ·  MPU6050",
           font=font("segoeui.ttf", 26), fill=(170, 230, 185))

    chips = ["Bluetooth + voice", "Obstacle avoidance", "Follow-me", "Patrol",
             "Line follower", "Live Wi-Fi radar", "Joystick dashboard", "OTA updates"]
    f = font("seguisb.ttf", 21)
    x, y = 70, 340
    for chip in chips:
        tw = d.textlength(chip, font=f)
        if x + tw + 36 > 700:
            x, y = 70, y + 56
        d.rounded_rectangle((x, y, x + tw + 32, y + 42), 21, outline=GREEN, width=2, fill=(10, 40, 22))
        d.text((x + 16, y + 7), chip, font=f, fill=(220, 255, 228))
        x += tw + 46

    d.text((70, 572), "EMSI · Projet de Fin de Module · 2024–2025",
           font=font("segoeui.ttf", 20), fill=(120, 170, 135))
    bg.convert("RGB").save(OUT / "banner.png", optimize=True)


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    f = robot_photos()
    app_screens()
    banner(f)
    print("done:", ", ".join(p.name for p in sorted(OUT.glob("*.*"))))
