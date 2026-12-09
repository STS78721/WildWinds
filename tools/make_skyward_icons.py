"""Generate original Celestial SkywardTears (Switch 2 Edition) icon & emblem artwork.

Zero copyrighted game assets: uses pure Pillow 4x-supersampled vector geometry to emit:
  runtime/totk.png              512 px rounded celestial sapphire & gold app tile
  runtime/totk.ico              Multi-size Windows executable icon (16..256 px)
  runtime/skyward_emblem.png    512 px floating winged sacred-tear astrolabe on alpha (Setup Wizard hero)
  launcher/assets/skyward.ico   Launcher executable icon (synced from runtime/totk.ico)
  launcher/assets/skyward.png   Launcher header icon (synced from runtime/totk.png)

Usage: python tools/make_skyward_icons.py
"""

from __future__ import annotations

import math
import shutil
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
SS = 4

# SkywardTears — Switch 2 Edition Celestial Palette (distinct from Switch 1 forest-green Zonai)
SKY_TOP = (20, 38, 72)
SKY_MID = (12, 23, 46)
SKY_BOT = (6, 12, 26)
AZURE = (56, 217, 255)
AZURE_DEEP = (22, 136, 198)
AZURE_PALE = (176, 242, 255)
GOLD = (244, 204, 96)
GOLD_BRIGHT = (255, 234, 152)
GOLD_DEEP = (182, 134, 38)
IVORY = (244, 248, 255)


def lerp(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(len(a)))


def sky_gradient(size: int) -> Image.Image:
    g = Image.new("RGB", (1, size))
    for y in range(size):
        t = y / max(1, size - 1)
        col = lerp(SKY_TOP, SKY_MID, t * 2.0) if t < 0.5 else lerp(SKY_MID, SKY_BOT, (t - 0.5) * 2.0)
        g.putpixel((0, y), col)
    return g.resize((size, size))


def draw_star4(d: ImageDraw.ImageDraw, cx: float, cy: float, r: float, fill) -> None:
    pts = []
    for i in range(8):
        ang = i * math.pi / 4.0
        rad = r if i % 2 == 0 else r * 0.26
        pts.append((cx + math.cos(ang) * rad, cy + math.sin(ang) * rad))
    d.polygon(pts, fill=fill)


def draw_tear_shape(cx: float, cy: float, w: float, h: float, steps: int = 64) -> list[tuple[float, float]]:
    """Smooth sacred skyward teardrop pointed at top, luminous fuller bulb at bottom."""
    pts: list[tuple[float, float]] = []
    top_y = cy - h * 0.54
    for i in range(steps):
        t = (i / steps) * 2.0 * math.pi
        # Parametric teardrop: x = sin(t) * sin(t/2)^1.15, y = -cos(t)
        s = math.sin(t * 0.5)
        x = cx + w * 0.50 * math.sin(t) * (abs(s) ** 0.85)
        y = top_y + h * (0.5 - 0.5 * math.cos(t))
        pts.append((x, y))
    return pts


def draw_wing_feathers(
    d: ImageDraw.ImageDraw,
    cx: float,
    cy: float,
    s: float,
    side: int,
    fill_outer,
    fill_inner,
    outline,
) -> None:
    """Stylized celestial sky-island wing sweeping gracefully outward & upward."""
    # Upper main wing sweep
    p_outer = [
        (cx + side * s * 0.08, cy + s * 0.03),
        (cx + side * s * 0.24, cy - s * 0.14),
        (cx + side * s * 0.43, cy - s * 0.21),
        (cx + side * s * 0.37, cy - s * 0.08),
        (cx + side * s * 0.41, cy - s * 0.02),
        (cx + side * s * 0.31, cy + s * 0.05),
        (cx + side * s * 0.34, cy + s * 0.11),
        (cx + side * s * 0.21, cy + s * 0.13),
        (cx + side * s * 0.10, cy + s * 0.10),
    ]
    d.polygon(p_outer, fill=fill_outer, outline=outline, width=max(2, int(s * 0.008)))

    # Inner luminous feather highlight
    p_inner = [
        (cx + side * s * 0.12, cy + s * 0.02),
        (cx + side * s * 0.25, cy - s * 0.09),
        (cx + side * s * 0.37, cy - s * 0.15),
        (cx + side * s * 0.30, cy - s * 0.03),
        (cx + side * s * 0.22, cy + s * 0.05),
        (cx + side * s * 0.12, cy + s * 0.07),
    ]
    d.polygon(p_inner, fill=fill_inner)


def draw_triforce(d: ImageDraw.ImageDraw, cx: float, cy: float, tri_h: float, fill, outline) -> None:
    half_w = tri_h * 0.57735
    top = (cx, cy - tri_h * 0.60)
    mid_l = (cx - half_w * 0.5, top[1] + tri_h * 0.5)
    mid_r = (cx + half_w * 0.5, top[1] + tri_h * 0.5)
    bot_l = (cx - half_w, top[1] + tri_h)
    bot_m = (cx, top[1] + tri_h)
    bot_r = (cx + half_w, top[1] + tri_h)
    w = max(1, int(tri_h * 0.045))
    for tri in ((top, mid_r, mid_l), (mid_l, bot_m, bot_l), (mid_r, bot_r, bot_m)):
        d.polygon(tri, fill=fill, outline=outline, width=w)


def draw_celestial_crest(layer: Image.Image, cx: float, cy: float, s: float) -> None:
    """Draw the core SkywardTears emblem (astrolabe ring, twin wings, glowing sacred tear + Triforce)."""
    # Soft astral glow halo behind emblem
    glow = Image.new("RGBA", layer.size, (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    gd.ellipse((cx - s * 0.42, cy - s * 0.42, cx + s * 0.42, cy + s * 0.42), fill=AZURE + (62,))
    gd.ellipse((cx - s * 0.26, cy - s * 0.24, cx + s * 0.26, cy + s * 0.28), fill=GOLD + (56,))
    glow = glow.filter(ImageFilter.GaussianBlur(s * 0.065))
    layer.alpha_composite(glow)

    d = ImageDraw.Draw(layer)

    # Outer engraved astrolabe ring (azure energy + inner sacred gold ring)
    r_out = s * 0.37
    r_in = s * 0.315
    d.ellipse((cx - r_out, cy - r_out, cx + r_out, cy + r_out), outline=AZURE + (235,), width=max(2, int(s * 0.020)))
    d.ellipse((cx - r_in, cy - r_in, cx + r_in, cy + r_in), outline=GOLD + (195,), width=max(2, int(s * 0.010)))

    # 8 cardinal/diagonal celestial compass ticks along the astrolabe ring
    for i in range(8):
        ang = i * (math.pi / 4.0)
        major = (i % 2 == 0)
        r0 = r_out - s * (0.032 if major else 0.018)
        r1 = r_out + s * (0.046 if major else 0.022)
        col = GOLD_BRIGHT + (245,) if major else AZURE_PALE + (210,)
        w = max(2, int(s * (0.016 if major else 0.009)))
        d.line(
            (cx + math.cos(ang) * r0, cy + math.sin(ang) * r0, cx + math.cos(ang) * r1, cy + math.sin(ang) * r1),
            fill=col,
            width=w,
        )
        if major:
            dx = cx + math.cos(ang) * r_out
            dy = cy + math.sin(ang) * r_out
            dr = s * 0.026
            d.polygon([(dx, dy - dr), (dx + dr, dy), (dx, dy + dr), (dx - dr, dy)], fill=GOLD_BRIGHT + (255,))

    # Twin celestial skyward wings cradling the sacred tear
    for side in (-1, 1):
        draw_wing_feathers(
            d,
            cx,
            cy + s * 0.02,
            s * 0.96,
            side,
            fill_outer=GOLD + (248,),
            fill_inner=AZURE_PALE + (235,),
            outline=GOLD_DEEP + (255,),
        )

    # Drop shadow behind the central sacred tear
    sh = Image.new("RGBA", layer.size, (0, 0, 0, 0))
    sd = ImageDraw.Draw(sh)
    sd.polygon(draw_tear_shape(cx, cy + s * 0.035, s * 0.34, s * 0.56), fill=(4, 10, 24, 155))
    sh = sh.filter(ImageFilter.GaussianBlur(s * 0.022))
    layer.alpha_composite(sh)

    # Central Sacred Tear (outer brushed gold bevel + luminous azure-crystal body + inner highlight)
    d = ImageDraw.Draw(layer)
    outer_tear = draw_tear_shape(cx, cy + s * 0.01, s * 0.345, s * 0.565)
    mid_tear = draw_tear_shape(cx, cy + s * 0.014, s * 0.285, s * 0.485)
    core_tear = draw_tear_shape(cx, cy + s * 0.022, s * 0.215, s * 0.380)
    d.polygon(outer_tear, fill=GOLD + (255,), outline=GOLD_DEEP + (255,), width=max(2, int(s * 0.010)))
    d.polygon(mid_tear, fill=AZURE_DEEP + (255,))
    d.polygon(core_tear, fill=AZURE + (245,))

    # Specular crystal facet glint along upper-left curve of the tear (cleanly above the Triforce)
    glint = [
        (cx - s * 0.012, cy - s * 0.165),
        (cx - s * 0.062, cy - s * 0.025),
        (cx - s * 0.030, cy - s * 0.010),
        (cx + s * 0.004, cy - s * 0.115),
    ]
    d.polygon(glint, fill=IVORY + (205,))

    # Radiant Golden Triforce embedded inside the heart of the Sacred Tear
    draw_triforce(d, cx, cy + s * 0.105, s * 0.165, fill=GOLD_BRIGHT + (255,), outline=GOLD_DEEP + (255,))

    # Crown starlight glint at the tip of the tear
    draw_star4(d, cx, cy - s * 0.275, s * 0.056, IVORY + (245,))
    draw_star4(d, cx, cy - s * 0.275, s * 0.032, GOLD_BRIGHT + (255,))


def make_tile(px: int = 512) -> Image.Image:
    size = px * SS
    rad = int(size * 0.22)
    bg = sky_gradient(size).convert("RGBA")
    mask = Image.new("L", (size, size), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, size - 1, size - 1), rad, fill=255)

    # Ambient celestial nebula vignette + subtle corner starlight
    nebula = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    nd = ImageDraw.Draw(nebula)
    nd.ellipse((size * 0.08, size * 0.04, size * 0.92, size * 0.88), fill=AZURE_DEEP + (58,))
    nd.ellipse((size * 0.20, size * 0.62, size * 0.80, size * 1.05), fill=GOLD_DEEP + (42,))
    nebula = nebula.filter(ImageFilter.GaussianBlur(size * 0.09))
    bg.alpha_composite(nebula)

    stars = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    sd = ImageDraw.Draw(stars)
    for sx, sy, sr, col in [
        (0.16, 0.17, 0.042, GOLD_BRIGHT + (235,)),
        (0.84, 0.19, 0.036, AZURE_PALE + (225,)),
        (0.83, 0.82, 0.040, GOLD_BRIGHT + (210,)),
        (0.17, 0.81, 0.032, AZURE_PALE + (195,)),
        (0.28, 0.11, 0.018, IVORY + (170,)),
        (0.74, 0.88, 0.018, IVORY + (165,)),
    ]:
        draw_star4(sd, size * sx, size * sy, size * sr, col)
    bg.alpha_composite(stars)

    # Central SkywardTears winged sacred-tear crest
    draw_celestial_crest(bg, size * 0.50, size * 0.50, size * 0.88)

    # Brushed gold outer rim + luminous azure inner trim
    rim = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    rd = ImageDraw.Draw(rim)
    rd.rounded_rectangle(
        (int(size * 0.014), int(size * 0.014), int(size * 0.986), int(size * 0.986)),
        rad,
        outline=GOLD + (230,),
        width=max(2, int(size * 0.020)),
    )
    rd.rounded_rectangle(
        (int(size * 0.044), int(size * 0.044), int(size * 0.956), int(size * 0.956)),
        int(rad * 0.88),
        outline=AZURE + (150,),
        width=max(2, int(size * 0.009)),
    )
    bg.alpha_composite(rim)
    bg.putalpha(Image.composite(bg.getchannel("A"), Image.new("L", (size, size), 0), mask))
    return bg.resize((px, px), Image.LANCZOS)


def make_emblem(px: int = 512) -> Image.Image:
    """Floating SkywardTears Winged Tear & Astrolabe on transparent alpha for the Setup Wizard hero."""
    size = px * SS
    canvas = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    draw_celestial_crest(canvas, size * 0.50, size * 0.50, size * 0.94)
    sd = ImageDraw.Draw(canvas)
    for sx, sy, sr, col in [
        (0.14, 0.24, 0.042, GOLD_BRIGHT + (235,)),
        (0.86, 0.22, 0.036, AZURE_PALE + (225,)),
        (0.84, 0.78, 0.032, GOLD_BRIGHT + (210,)),
        (0.16, 0.76, 0.028, AZURE_PALE + (195,)),
    ]:
        draw_star4(sd, size * sx, size * sy, size * sr, col)
    return canvas.resize((px, px), Image.LANCZOS)


def save_ico(tile_512: Image.Image, out_ico: Path) -> None:
    out_ico.parent.mkdir(parents=True, exist_ok=True)
    sizes = [(256, 256), (128, 128), (64, 64), (48, 48), (32, 32), (24, 24), (16, 16)]
    tile_512.save(out_ico, format="ICO", sizes=sizes)


def main() -> None:
    tile = make_tile(512)
    emblem = make_emblem(512)

    rt_png = ROOT / "runtime" / "totk.png"
    rt_ico = ROOT / "runtime" / "totk.ico"
    rt_emb = ROOT / "runtime" / "skyward_emblem.png"
    la_ico = ROOT / "launcher" / "assets" / "skyward.ico"
    la_png = ROOT / "launcher" / "assets" / "skyward.png"

    tile.save(rt_png, optimize=True)
    emblem.save(rt_emb, optimize=True)
    save_ico(tile, rt_ico)
    la_ico.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(rt_ico, la_ico)
    shutil.copy2(rt_png, la_png)

    for p in (rt_png, rt_ico, rt_emb, la_ico, la_png):
        print(f"wrote {p.relative_to(ROOT)} ({p.stat().st_size:,} bytes)")


if __name__ == "__main__":
    main()
