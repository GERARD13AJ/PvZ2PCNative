"""Pictures of the last world, painted on the user's own PC from the user's own copies.

island(pak)   the first game's menu house and lawn on a hanging rock split by the rift
scorched(img) the red difficulty chile of PvZ 2, burnt black with a purple tone

Nothing here ships game art: both pictures are made from files the user already has.
"""
from __future__ import annotations

import io
import math
import random
import struct
from pathlib import Path

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageEnhance, ImageFilter


class Pak:
    """main.pak of Plants vs. Zombies (2009, GOTY). Read-only."""

    def __init__(self, path: Path) -> None:
        self.raw = path.read_bytes().translate(bytes(i ^ 0xF7 for i in range(256)))
        if self.raw[:4] != b"\xc0\x4a\xc0\xba":
            raise ValueError(f"{path} is not a PopCap pak")
        entries, pos = [], 8
        while self.raw[pos] == 0:
            n = self.raw[pos + 1]
            name = self.raw[pos + 2:pos + 2 + n].decode("latin-1").replace("\\", "/").lower()
            entries.append((name, struct.unpack_from("<I", self.raw, pos + 2 + n)[0]))
            pos += 2 + n + 12
        pos += 1
        self.index = {}
        for name, size in entries:
            self.index[name] = (pos, size)
            pos += size

    def data(self, name: str) -> bytes:
        start, size = self.index[name.lower()]
        return self.raw[start:start + size]

    def image(self, name: str) -> Image.Image:
        """A picture with its separate alpha mask (name_.png) when it has one."""
        name = name.lower()
        picture = Image.open(io.BytesIO(self.data(name)))
        mask = name.rsplit(".", 1)[0] + "_.png"
        if name.endswith(".jpg") and mask in self.index:
            alpha = Image.open(io.BytesIO(self.data(mask))).convert("L").resize(picture.size)
            picture = picture.convert("RGB")
            picture.putalpha(alpha)
            return picture
        return picture.convert("RGBA")


def bleed(picture: Image.Image) -> Image.Image:
    """Give invisible pixels the colour of their neighbours, so scaling leaves no dark rim."""
    a = np.array(picture.convert("RGBA")).astype(np.float32)
    known = a[..., 3] > 0
    for _ in range(6):
        total, count = np.zeros_like(a[..., :3]), np.zeros(known.shape, np.float32)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            k = np.roll(known, (dy, dx), (0, 1))
            total += np.roll(a[..., :3], (dy, dx), (0, 1)) * k[..., None]
            count += k
        new = ~known & (count > 0)
        a[new, :3] = total[new] / count[new][:, None]
        known = known | new
    return Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA")


def scorched(red: Image.Image) -> Image.Image:
    a = np.array(red.convert("RGBA")).astype(np.float32)
    rgb, alpha = a[..., :3] / 255.0, a[..., 3:]
    high, low = rgb.max(2), rgb.min(2)
    saturation = np.where(high > 0, (high - low) / np.maximum(high, 1e-3), 0)
    light = rgb @ np.array([0.45, 0.4, 0.15], np.float32)
    light = np.clip((light - 0.12) / 0.75, 0, 1)[..., None]
    coal, violet, shine = (np.array(c, np.float32) for c in ((0.05, 0.03, 0.07), (0.23, 0.11, 0.33), (0.66, 0.45, 0.86)))
    skin = np.where(light < 0.62, coal + (violet - coal) * light / 0.62, violet + (shine - violet) * (light - 0.62) / 0.38)
    stem = (rgb[..., 1] > rgb[..., 0] * 1.05)[..., None]
    skin = np.where(stem, skin * np.array([0.62, 0.62, 0.55], np.float32), skin)
    face = np.clip((0.5 - saturation) / 0.25, 0, 1)[..., None] * (high > 0.45)[..., None]
    out = skin * (1 - face) + rgb * np.array([0.92, 0.88, 1.0], np.float32) * face
    return bleed(Image.fromarray(np.concatenate([out * 255, alpha], 2).clip(0, 255).astype(np.uint8), "RGBA"))


def island(pak: Pak, sizes: list[tuple[int, int]]) -> list[Image.Image]:
    K, rnd = 3, random.Random(7)
    W, H = 345 * K, 612 * K
    out = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    top = pak.image("reanim/selectorscreen_bg_center.jpg").crop((0, 0, 480, 290))
    s = W * 0.97 / 480
    top = top.resize((int(480 * s), int(290 * s)), Image.LANCZOS)
    # Rock: the first game's earth, tiled and cut as a hanging cone with painted facets.
    earth = pak.image("reanim/selectorscreen_bg_right.jpg").convert("RGB").crop((150, 470, 330, 556))
    earth = earth.resize((earth.width * 3, earth.height * 3), Image.LANCZOS)
    tile = Image.new("RGB", (W, H))
    for y in range(0, H, earth.height):
        for x in range(0, W, earth.width):
            t = earth if (x // earth.width) % 2 == 0 else earth.transpose(Image.FLIP_LEFT_RIGHT)
            tile.paste(t if (y // earth.height) % 2 == 0 else t.transpose(Image.FLIP_TOP_BOTTOM), (x, y))
    y0 = int(H * 0.36)

    def edge(side: int) -> list[tuple[float, float]]:
        points, n = [], 15
        for i in range(n + 1):
            t = i / n
            w = W * 0.47 * (1 - t) ** 0.80 * (1 + 0.06 * math.sin(9 * t))
            points.append((W / 2 + side * w + (rnd.uniform(-1, 1) * W * 0.035 if 0 < i < n else 0) + W * 0.03 * t,
                           y0 + t * (H * 0.975 - y0) + rnd.uniform(-1, 1) * H * 0.008))
        return points

    left, right = edge(-1), edge(1)
    outline = left + right[::-1]
    mask = Image.new("L", (W, H), 0)
    ImageDraw.Draw(mask).polygon(outline, fill=255)
    shade = Image.new("RGB", (W, H), (255, 255, 255))
    draw = ImageDraw.Draw(shade)
    for i in range(len(left) - 1):
        a, b, e, f = left[i], left[i + 1], right[i], right[i + 1]
        cuts = (0.18, 0.42, 0.66, 0.86)
        upper = [a] + [(a[0] + (e[0] - a[0]) * q, a[1] + rnd.uniform(-9, 9) * K) for q in cuts] + [e]
        lower = [b] + [(b[0] + (f[0] - b[0]) * q, b[1] + rnd.uniform(-9, 9) * K) for q in cuts] + [f]
        for j in range(5):
            v = max(35, min(255, (205, 235, 165, 120, 78)[j] - i * 5 + rnd.randint(-16, 16)))
            draw.polygon([upper[j], upper[j + 1], lower[j + 1], lower[j]], fill=(v, int(v * .95), int(v * .92)))
    rock = ImageChops.multiply(tile, shade.filter(ImageFilter.GaussianBlur(K)))
    rock = ImageEnhance.Brightness(rock).enhance(1.12).convert("RGBA")
    rock.putalpha(mask)
    ImageDraw.Draw(rock).line(outline + [outline[0]], fill=(38, 24, 16, 255), width=2 * K)
    out.alpha_composite(rock)

    def bolt(points, width, colour, blur) -> Image.Image:
        """A tapering crack; round joints keep it whole at the corners."""
        layer = Image.new("RGBA", (W, H), colour[:3] + (0,))
        d = ImageDraw.Draw(layer)
        for i in range(len(points) - 1):
            (x1, y1), (x2, y2) = points[i], points[i + 1]
            for q in range(61):
                t = q / 60
                r = max(K * 0.7, width * (1 - (i + t) / (len(points) - 1)) / 2)
                x, y = x1 + (x2 - x1) * t, y1 + (y2 - y1) * t
                d.ellipse((x - r, y - r, x + r, y + r), fill=colour)
        return layer.filter(ImageFilter.GaussianBlur(blur)) if blur else layer

    trunk = [(.54, .40), (.49, .47), (.57, .53), (.48, .60), (.56, .67), (.50, .75), (.545, .83), (.525, .93)]
    arms = ([(.57, .53), (.66, .56), (.70, .62)], [(.48, .60), (.38, .63), (.35, .70)], [(.56, .67), (.63, .70), (.645, .75)])
    for width, colour, blur in ((34, (70, 60, 190, 170), 10 * K), (20, (60, 225, 235, 220), 4 * K), (9, (238, 255, 255, 255), 0)):
        out.alpha_composite(bolt([(x * W, y * H) for x, y in trunk], width * K, colour, blur))
        for arm in arms:
            out.alpha_composite(bolt([(x * W, y * H) for x, y in arm], width * K * 0.5, colour, blur))
    out.putalpha(ImageChops.multiply(out.getchannel("A"), mask.filter(ImageFilter.MaxFilter(3))))

    w, h = top.size
    rim = [(0, 0), (w, 0), (w * .985, h * .66)]
    rim += [(w * (.985 - .97 * i / 14), h * (.70 + .25 * math.sin(math.pi * i / 14) + rnd.uniform(-.02, .02))) for i in range(1, 14)]
    rim.append((0, h * .62))
    cut = Image.new("L", top.size, 0)
    ImageDraw.Draw(cut).polygon(rim, fill=255)
    top.putalpha(ImageChops.multiply(top.getchannel("A"), cut))
    ox, ty = (W - w) // 2, y0 - int(h * 0.60)
    out.alpha_composite(top, (ox, ty))
    draw = ImageDraw.Draw(out)
    for (x1, y1), (x2, y2) in zip(rim[2:], rim[3:]):  # grass hanging over the rock
        n = max(1, int(abs(x2 - x1) / (3 * K)))
        for q in range(n):
            x, y = x1 + (x2 - x1) * q / n + ox, y1 + (y2 - y1) * q / n + ty
            draw.polygon([(x - 4 * K, y - 4 * K), (x + 4 * K, y - 4 * K), (x + rnd.uniform(-2, 2) * K, y + rnd.uniform(5, 14) * K)],
                         fill=(28, rnd.randint(70, 130), 58, 255))
    return [bleed(out.resize(size, Image.LANCZOS)) for size in sizes]
