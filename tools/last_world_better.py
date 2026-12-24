"""The pictures of the plants that stay better once fed: made on the player's PC from the first game's own.

Each function takes the name of a picture of that plant and the picture, and gives the new one, or None to
leave that picture out. Everything is drawn four times bigger and brought back, so that the lines are soft.
"""
from __future__ import annotations

from PIL import Image, ImageChops, ImageDraw, ImageEnhance, ImageFilter, ImageOps

BIG = 4


def tint(p: Image.Image, dark, middle, light, contrast: float = 1.0) -> Image.Image:
    """The same picture in other colours, by how light each point is."""
    grey = ImageOps.grayscale(p.convert("RGB"))
    if contrast != 1.0:
        grey = ImageEnhance.Contrast(grey).enhance(contrast)
    out = ImageOps.colorize(grey, dark, light, middle).convert("RGBA")
    out.putalpha(p.getchannel("A"))
    return out


def draw_on(p: Image.Image, paint) -> Image.Image:
    """paint(draw, k) draws over the picture, k times bigger, and nothing gets out of its shape."""
    top = Image.new("RGBA", (p.width * BIG, p.height * BIG), (0, 0, 0, 0))
    paint(ImageDraw.Draw(top), BIG)
    top = top.resize(p.size, Image.LANCZOS)
    top.putalpha(ImageChops.multiply(top.getchannel("A"), p.getchannel("A")))
    return Image.alpha_composite(p, top)


def line(d: ImageDraw.ImageDraw, k: int, points, colour, width: float) -> None:
    points = [(x * k, y * k) for x, y in points]
    r = width * k / 2
    d.line(points, fill=colour, width=round(width * k), joint="curve")
    for x, y in (points[0], points[-1]):
        d.ellipse((x - r, y - r, x + r, y + r), fill=colour)


def curve(a, b, c, n: int = 14) -> list[tuple[float, float]]:
    return [((1 - t) ** 2 * a[0] + 2 * t * (1 - t) * b[0] + t * t * c[0], (1 - t) ** 2 * a[1] + 2 * t * (1 - t) * b[1] + t * t * c[1]) for t in (i / n for i in range(n + 1))]


def wallnut(name: str, p: Image.Image) -> Image.Image | None:
    """Angry, with its muscles showing and no arms."""
    if "BODY" not in name and "CRACKED" not in name:
        return None                                  # its blinks are of the calm eyes
    edge, shade, shine, skin = (45, 24, 4, 255), (92, 58, 12, 235), (226, 184, 92, 215), (176, 134, 44, 255)

    def paint(d, k):
        # Chest, belly and sides: a dark line under each muscle and a light one over it.
        for a, b, c in (((29, 60), (40, 73), (57, 65)), ((59, 65), (72, 72), (82, 58))):
            line(d, k, curve(a, b, c), shade, 2.6)
            line(d, k, curve((a[0] + 3, a[1] - 3), (b[0], b[1] - 5), (c[0] - 3, c[1] - 4)), shine, 1.5)
        line(d, k, [(58, 58), (58, 90)], shade, 2.0)
        for y in (74, 82):
            line(d, k, curve((43, y), (50, y + 4), (56, y)), shade, 1.8)
            line(d, k, curve((60, y), (67, y + 4), (73, y - 1)), shade, 1.8)
        line(d, k, curve((22, 58), (27, 74), (36, 86)), shade, 2.0)
        line(d, k, curve((88, 55), (86, 70), (79, 83)), shade, 2.0)
        # The lids come down over the eyes, and the brows over them.
        d.polygon([(x * k, y * k) for x, y in ((31, 25), (57, 29), (56, 39), (32, 31))], fill=skin)
        d.polygon([(x * k, y * k) for x, y in ((62, 29), (87, 23), (86, 29), (63, 38))], fill=skin)
        line(d, k, [(31, 29), (56, 39)], edge, 5.2)
        line(d, k, [(63, 38), (87, 27)], edge, 5.2)
        line(d, k, [(57, 30), (58, 34)], shade, 1.6)
        line(d, k, [(62, 29), (61, 33)], shade, 1.6)
        # Teeth clenched.
        mouth = [(47, 53), (60, 49), (74, 52), (72, 57), (60, 55), (49, 58)]
        d.polygon([(x * k, y * k) for x, y in mouth], fill=(250, 246, 226, 255))
        line(d, k, [*mouth, mouth[0]], edge, 1.8)
        for x in (54, 60, 66):
            line(d, k, [(x, 50.5), (x, 56)], edge, 1.0)

    return draw_on(p.convert("RGBA"), paint)


def pumpkin(name: str, p: Image.Image) -> Image.Image:
    """Of riveted iron."""
    p = tint(p, (14, 17, 24), (112, 124, 142), (240, 247, 255), 1.25)
    if "FRONT" not in name:
        return p

    def paint(d, k):
        for x, y in ((13, 28), (24, 63), (40, 70), (60, 73), (80, 70), (96, 63), (107, 28), (60, 20), (34, 22), (86, 22)):
            d.ellipse(((x - 2.6) * k, (y - 2.6) * k, (x + 2.6) * k, (y + 2.6) * k), fill=(30, 35, 45, 255))
            d.ellipse(((x - 1.9) * k, (y - 2.1) * k, (x + 1.7) * k, (y + 1.5) * k), fill=(196, 208, 224, 255))
    return draw_on(p, paint)


def torchwood(name: str, p: Image.Image) -> Image.Image:
    """Burnt to obsidian, with its fire white hot: gold only where it ends (blue looked like ice)."""
    if "FIRE" in name or "SPARK" in name:
        alpha = p.getchannel("A")
        inside = alpha.resize((p.width * BIG, p.height * BIG), Image.LANCZOS).filter(ImageFilter.GaussianBlur(3.2 * BIG)).resize(p.size, Image.LANCZOS)
        heat = inside.point([0 if v < 95 else min(255, round((v - 95) * 255 / 95)) for v in range(256)])
        out = ImageOps.colorize(heat, (255, 132, 10), (255, 255, 252), (255, 226, 96), midpoint=88).convert("RGBA")
        # Several whites: pure at the bottom, ivory up to the points, cream in the middle and pearl to light grey in the folds the first game's flame has.
        rise = Image.linear_gradient("L").resize(p.size)                # 0 at the top
        ivory = rise.point([max(0, min(255, round((150 - v) * 2.2))) for v in range(256)])
        out = Image.composite(Image.new("RGBA", p.size, (255, 241, 196, 255)), out, ImageChops.multiply(ivory, heat))
        folds = ImageOps.grayscale(p.convert("RGB")).filter(ImageFilter.GaussianBlur(0.6))
        seen = sorted(v for v, a in zip(folds.getdata(), alpha.getdata()) if a > 200)
        low, high = seen[len(seen) // 20], seen[len(seen) * 9 // 10]
        deep = [max(0.0, min(1.0, (high - v) / max(1, high - low))) for v in range(256)]
        for colour, start, most in (((243, 241, 236), 0.1, 205), ((216, 217, 224), 0.42, 220), ((179, 180, 191), 0.8, 195)):
            mask = folds.point([round(max(0.0, min(1.0, (d - start) / 0.18)) * most) for d in deep])
            out = Image.composite(Image.new("RGBA", p.size, (*colour, 255)), out, ImageChops.multiply(mask, heat))
        out.putalpha(alpha)
        return out
    if "EYES" in name or "MOUTH" in name:
        return tint(p, (8, 6, 16), (120, 150, 200), (255, 255, 255), 1.3)
    p = tint(p, (4, 3, 9), (46, 40, 72), (176, 170, 226), 1.5)

    def paint(d, k):
        for a, b, c in (((30, 14), (28, 30), (33, 44)), ((70, 12), (75, 26), (72, 40)), ((44, 48), (52, 56), (50, 64)), ((16, 58), (22, 52), (30, 52))):
            line(d, k, curve(a, b, c), (214, 214, 255, 170), 1.6)
        for eye in (((42, 22), (51, 25), (60, 25)), ((69, 25), (74, 24), (78, 21))):
            line(d, k, curve(*eye), (255, 255, 255, 255), 3.0)
    return draw_on(p, paint)


HALO = 26                                             # how far the light of the white fire gets, in points


def halo(p: Image.Image) -> Image.Image:
    """The light round a flame: a picture HALO points bigger on each side."""
    shape = Image.new("L", (p.width + 2 * HALO, p.height + 2 * HALO), 0)
    shape.paste(p.getchannel("A"), (HALO, HALO))
    wide, near = shape.filter(ImageFilter.GaussianBlur(11)), shape.filter(ImageFilter.GaussianBlur(4))
    out = ImageOps.colorize(near, (255, 150, 30), (255, 250, 214), (255, 206, 90)).convert("RGBA")
    out.putalpha(ImageChops.lighter(wide.point(lambda v: v * 200 // 255), near.point(lambda v: v * 215 // 255)))
    return out


def snowpea(name: str, p: Image.Image) -> Image.Image:
    """Its leaves frosted; the flame is a layer of its own (FLAME)."""
    if "PEASHOOTER" in name:
        return tint(p, (4, 40, 70), (70, 168, 190), (226, 252, 255))
    if "FIRE" in name:
        return tint(p, (20, 90, 220), (96, 200, 255), (244, 254, 255))
    return ImageEnhance.Contrast(p.convert("RGBA")).enhance(1.12) if "HEAD" in name or "CRYSTAL" in name else p


def puffshroom(name: str, p: Image.Image) -> Image.Image:
    """Grown up: bigger (last_world_cast.SIZE) and of a deeper colour."""
    if "HEAD" not in name:
        return p
    colour = ImageEnhance.Color(p.convert("RGBA")).enhance(1.45)
    colour.putalpha(p.getchannel("A"))
    return colour


BETTER = {"wallnut": wallnut, "pumpkin": pumpkin, "torchwood": torchwood, "snowpea": snowpea, "puffshroom": puffshroom}
# A flame on a plant that had none: track it goes with, picture that track must show, its three pictures and where.
FLAME = {"snowpea": ("anim_face", "IMAGE_REANIM_SNOWPEA_HEAD", [f"IMAGE_REANIM_TORCHWOOD_FIRE1{c}" for c in "ABC"], (0.78, 0, 0, 0.86, 1, -37))}
