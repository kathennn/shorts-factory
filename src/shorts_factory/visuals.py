from __future__ import annotations

import hashlib
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

WIDTH, HEIGHT = 1080, 1920


def _palette(prompt: str) -> tuple[tuple[int, int, int], tuple[int, int, int], tuple[int, int, int]]:
    p = prompt.lower()
    if any(k in p for k in ("sunset", "dusk", "warm", "cottage", "gold")):
        return (25, 22, 48), (125, 60, 63), (242, 170, 87)
    if any(k in p for k in ("snow", "ice", "cold", "blue", "winter")):
        return (12, 21, 48), (41, 82, 121), (143, 208, 232)
    if any(k in p for k in ("ocean", "sea", "ship", "island", "lighthouse", "coast")):
        return (5, 18, 42), (13, 66, 91), (56, 163, 177)
    if any(k in p for k in ("letter", "mailbox", "street", "train", "platform")):
        return (30, 20, 42), (105, 46, 62), (237, 144, 91)
    return (13, 17, 42), (48, 42, 91), (100, 185, 205)


def _seed_for(text: str, extra: int) -> int:
    digest = hashlib.sha256((text + str(extra)).encode("utf-8")).digest()
    return int.from_bytes(digest[:8], "big") % (2**32)


def _gradient(top: tuple[int, int, int], bottom: tuple[int, int, int]) -> Image.Image:
    y = np.linspace(0, 1, HEIGHT, dtype=np.float32)[:, None, None]
    a = np.asarray(top, dtype=np.float32)[None, None, :]
    b = np.asarray(bottom, dtype=np.float32)[None, None, :]
    arr = np.tile(a * (1 - y) + b * y, (1, WIDTH, 1)).astype(np.uint8)
    return Image.fromarray(arr, "RGB")


def generate_scene_image(prompt: str, output: str | Path, seed: int = 0, style: str = "cinematic") -> Path:
    """Create a deterministic, text-free 1080x1920 illustrated scene from a scene prompt."""
    prompt = prompt or "cinematic mysterious landscape"
    rng = np.random.default_rng(_seed_for(prompt, seed))
    top, middle, glow = _palette(prompt)
    image = _gradient(top, middle).convert("RGBA")
    d = ImageDraw.Draw(image, "RGBA")

    # Soft atmospheric halo behind the focal point.
    halo = Image.new("RGBA", (WIDTH, HEIGHT), (0, 0, 0, 0))
    hd = ImageDraw.Draw(halo, "RGBA")
    hx = int(WIDTH * rng.uniform(.35, .68)); hy = int(HEIGHT * rng.uniform(.28, .46))
    for radius, alpha in ((390, 12), (290, 18), (190, 25)):
        hd.ellipse((hx-radius, hy-radius, hx+radius, hy+radius), fill=(*glow, alpha))
    image = Image.alpha_composite(image, halo.filter(ImageFilter.GaussianBlur(85)))
    d = ImageDraw.Draw(image, "RGBA")

    # Stars / floating dust give the still a little depth before camera animation.
    for _ in range(95):
        x, y = int(rng.integers(20, WIDTH - 20)), int(rng.integers(25, int(HEIGHT * .72)))
        r = int(rng.choice([2, 3, 4, 5]))
        d.ellipse((x-r, y-r, x+r, y+r), fill=(235, 241, 255, int(rng.integers(65, 180))))
    d.ellipse((WIDTH * .73, HEIGHT * .15, WIDTH * .85, HEIGHT * .21), fill=(*glow, 205))

    p = prompt.lower()
    horizon = int(HEIGHT * .68)
    # Depth layers: far ridges, nearer silhouettes, and a reflective foreground.
    far = [(0, horizon)]
    for i in range(9):
        x = int(i * WIDTH / 8)
        y = int(HEIGHT * (.50 + rng.uniform(-.05, .08)))
        far.append((x, y))
    far.extend([(WIDTH, horizon), (WIDTH, HEIGHT), (0, HEIGHT)])
    d.polygon(far, fill=(15, 25, 48, 155))
    d.polygon([(0, int(HEIGHT*.72)), (WIDTH*.22, int(HEIGHT*.65)), (WIDTH*.49, int(HEIGHT*.73)), (WIDTH*.76, int(HEIGHT*.64)), (WIDTH, int(HEIGHT*.72)), (WIDTH, HEIGHT), (0, HEIGHT)], fill=(7, 16, 32, 230))

    # Motif-specific hero object, all shapes remain free of rendered lettering.
    if "lighthouse" in p or "faro" in p:
        x = int(WIDTH * .55); base_y = int(HEIGHT * .76)
        beam = Image.new("RGBA", (WIDTH, HEIGHT), (0, 0, 0, 0))
        bd = ImageDraw.Draw(beam, "RGBA")
        bd.polygon([(x-20, base_y-650), (WIDTH, base_y-890), (WIDTH, base_y-360), (x+30, base_y-570)], fill=(255, 231, 170, 35))
        image = Image.alpha_composite(image, beam.filter(ImageFilter.GaussianBlur(16)))
        d = ImageDraw.Draw(image, "RGBA")
        d.polygon([(x-86, base_y), (x-51, base_y-505), (x+52, base_y-505), (x+86, base_y)], fill=(206, 199, 190, 255))
        d.rectangle((x-76, base_y-480, x+77, base_y-450), fill=(47, 48, 65, 255))
        d.rectangle((x-64, base_y-410, x+64, base_y-345), fill=(255, 212, 105, 255))
        d.polygon([(x-108, base_y-505), (x, base_y-590), (x+108, base_y-505)], fill=(53, 48, 62, 255))
        d.rectangle((x-13, base_y-245, x+13, base_y-180), fill=(255, 220, 124, 230))
    elif "elevator" in p or "ascensor" in p or "corridor" in p:
        x0, x1 = int(WIDTH*.22), int(WIDTH*.78)
        d.polygon([(x0, int(HEIGHT*.28)), (x1, int(HEIGHT*.28)), (x1, int(HEIGHT*.76)), (x0, int(HEIGHT*.76))], fill=(39, 43, 63, 245), outline=(188, 153, 110, 220), width=8)
        d.line((WIDTH*.5, HEIGHT*.29, WIDTH*.5, HEIGHT*.76), fill=(210, 190, 160, 190), width=5)
        d.rounded_rectangle((WIDTH*.82, HEIGHT*.42, WIDTH*.9, HEIGHT*.62), radius=15, fill=(10, 15, 31, 210), outline=(*glow, 180), width=4)
        for i in range(5):
            yy = HEIGHT*.45 + i*38
            d.ellipse((WIDTH*.845, yy, WIDTH*.875, yy+26), fill=(255, 202, 120, 170 if i == 2 else 60))
        # Perspective floor lines.
        for xx in (0, WIDTH*.25, WIDTH*.75, WIDTH):
            d.line((WIDTH*.5, HEIGHT*.74, xx, HEIGHT), fill=(135, 147, 170, 45), width=4)
    elif "mailbox" in p or "letter" in p or "buzón" in p:
        x = int(WIDTH*.57); y = int(HEIGHT*.56)
        d.rounded_rectangle((x-155, y-115, x+155, y+205), radius=38, fill=(171, 48, 58, 255), outline=(244, 175, 123, 220), width=7)
        d.rectangle((x-118, y-45, x+118, y-15), fill=(47, 31, 43, 245))
        d.ellipse((x-185, y-145, x+185, y-70), fill=(213, 70, 72, 255))
        d.rectangle((x-17, y+205, x+17, y+530), fill=(83, 60, 57, 255))
        d.polygon([(x-70, y+70), (x+130, y+70), (x+130, y+190), (x-70, y+190)], fill=(247, 219, 171, 250))
        d.polygon([(x-70, y+70), (x+30, y+140), (x+130, y+70)], fill=(199, 166, 132, 255))
    elif "ship" in p or "sailor" in p or "ocean" in p or "sea" in p or "island" in p:
        # Moonlit ocean bands and a small ship silhouette.
        for i in range(13):
            yy = int(HEIGHT * (.67 + i*.025))
            d.arc((int(rng.integers(-150, 400)), yy, int(rng.integers(600, 1350)), yy+85), 0, 180, fill=(70, 180, 205, 70), width=4)
        x = int(WIDTH*.55); y = int(HEIGHT*.66)
        d.polygon([(x-210, y), (x+210, y), (x+145, y+87), (x-140, y+87)], fill=(15, 20, 35, 255))
        d.rectangle((x-23, y-145, x+23, y), fill=(25, 26, 39, 255))
        d.polygon([(x-20, y-138), (x-20, y-12), (x-142, y-35)], fill=(221, 205, 172, 240))
        d.polygon([(x+22, y-112), (x+22, y-8), (x+123, y-30)], fill=(177, 194, 202, 225))
    elif "train" in p or "platform" in p:
        vanishing = (WIDTH//2, int(HEIGHT*.42))
        d.polygon([vanishing, (0, int(HEIGHT*.78)), (0, int(HEIGHT*.83))], fill=(22, 25, 42, 255))
        d.polygon([vanishing, (WIDTH, int(HEIGHT*.78)), (WIDTH, int(HEIGHT*.83))], fill=(22, 25, 42, 255))
        for x in (WIDTH*.27, WIDTH*.73):
            d.line((vanishing[0], vanishing[1], x, HEIGHT), fill=(185, 153, 126, 180), width=10)
        d.rectangle((WIDTH*.2, HEIGHT*.58, WIDTH*.8, HEIGHT*.68), fill=(27, 37, 57, 255))
        for i in range(5):
            xx = WIDTH*.25 + i*WIDTH*.11
            d.rectangle((xx, HEIGHT*.59, xx+65, HEIGHT*.65), fill=(255, 195, 100, 210))
    else:
        # General cinematic centerpiece: a figure, object and a rim-lit ground plane.
        cx, cy = int(WIDTH*.52), int(HEIGHT*.58)
        d.ellipse((cx-135, cy-425, cx+135, cy-155), fill=(244, 180, 113, 50))
        d.ellipse((cx-54, cy-138, cx+54, cy-30), fill=(24, 22, 37, 255))
        d.polygon([(cx-115, cy+235), (cx-75, cy-75), (cx+72, cy-75), (cx+120, cy+235)], fill=(18, 19, 33, 255))
        d.line((cx-48, cy-8, cx-180, cy+95), fill=(18, 19, 33, 255), width=38)
        d.line((cx+47, cy-8, cx+173, cy+80), fill=(18, 19, 33, 255), width=38)
        d.ellipse((cx-170, cy+210, cx+170, cy+280), fill=(*glow, 95))

    # Vignette / caption-safe dark area.
    shade = Image.new("RGBA", (WIDTH, HEIGHT), (0, 0, 0, 0))
    sd = ImageDraw.Draw(shade, "RGBA")
    for i in range(15):
        y = int(HEIGHT * (.70 + i*.02))
        sd.rectangle((0, y, WIDTH, HEIGHT), fill=(4, 7, 15, 6 + i*4))
    image = Image.alpha_composite(image, shade)
    image = image.convert("RGB")
    out = Path(output)
    out.parent.mkdir(parents=True, exist_ok=True)
    image.save(out, format="PNG", optimize=True)
    return out
