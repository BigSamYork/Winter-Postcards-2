# Generates crisp painted sign textures (src/render/backdrop.hpp signTexture, M_SIGN) in textures/signs/*.png.
# Uses Windows' built-in Georgia font (no font files committed to the repository).
# Each output is a 768 x 256 RGBA PNG:
#   RGB   = painted board background, subtle plank grain, double gold border, corner studs, dark drop shadow, lettering
#   Alpha = gold-leaf / painted-lettering mask (0 = board wood, 255 = gold lettering & decorative trim)
# The shader uses Alpha to give Storybook a gleaming painted gold-leaf sheen and Miniature a warmer hand-painted finish.
# Wording reuses Winter Postcards 1's original fictional sign names (at the user's request).
# Usage: python tools/make_signs.py
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'textures', 'signs')
W, H = 768, 256

FONT_DIR = os.path.join(os.environ.get('WINDIR', r'C:\Windows'), 'Fonts')
FONT_REG = os.path.join(FONT_DIR, 'georgia.ttf')
FONT_BOLD = os.path.join(FONT_DIR, 'georgiab.ttf')

# Plate 21: 12 Driftless Region town store signs, picked per visit by H(0xc39d5a17) % 12.
TOWN_NAMES = [
    'TREMPEALEAU',
    'STRUM',
    'OSSEO',
    'WHITEHALL',
    'PIGEON FALLS',
    'WINONA',
    'ARCADIA',
    'BLAIR',
    'ETTRICK',
    'GALESVILLE',
    'ALMA',
    'PRAIRIE DU CHIEN',
]

# Village / train / market signboards: (filename, top_line, main_line, bottom_line, bg_rgb, border_rgb, accent_rgb)
VILLAGE_SIGNS = [
    # 12: Plate 24 StationSign (Village model 14)
    ('station', 'NORTH FORK LINE', 'EVERGREEN', 'WINTER HALT \u2022 FLAG STOP',
     (30, 56, 44), (218, 178, 96), (235, 200, 122)),
    # 13: Plate 26 CutterSign (Village model 15)
    ('cutter', 'THE PARISH OF NORTH FORK', 'CUTTER LANE', 'BELLS AT THE BEND',
     (30, 44, 62), (218, 180, 102), (236, 202, 126)),
    # 14: Plate 26 SledSign (Village model 16)
    ('sled', 'NORTH FORK \u2022 WINTER GREEN', 'SLED HILL', 'RETURN ALONG THE PINES',
     (66, 42, 28), (222, 182, 100), (238, 204, 126)),
    # 15: Plate 25 Market Stall (Village model 17)
    ('stall', 'WINTER NIGHT FAIR', 'CANDLE & CLOVE', 'MULLED PEARS \u2022 FIR CANDLES',
     (76, 24, 30), (222, 182, 100), (240, 208, 130)),
    # 16: Plate 25 Quern House / Windmill (Village model 20)
    ('mill', 'GROUND HERE DAILY', 'SOLSTICE MILL', 'CINNAMON \u2022 RYE',
     (32, 56, 42), (218, 178, 96), (235, 200, 122)),
    # 17: Plate 24 Locomotive board (Village model 0)
    ('loco', 'WINTER VALLEY', 'No. 24', 'SNOW DIVISION',
     (28, 54, 40), (220, 180, 96), (238, 204, 126)),
    # 18: Plate 24 Tender board (Village model 6)
    ('tender', 'NARROW GAUGE', 'EVERGREEN', 'VALLEY RAILWAY',
     (28, 54, 40), (220, 180, 96), (238, 204, 126)),
    # 19: Plate 24 Coach board (Village model 7)
    ('coach', 'EST. 1896', 'PARLOUR', 'WINTER SERVICE',
     (86, 42, 30), (220, 180, 96), (238, 204, 126)),
]


def load_font(path, size):
    return ImageFont.truetype(path, size)


def fit_font(text, path, max_w, start_size, min_size=18):
    dummy = Image.new('L', (16, 16))
    dr = ImageDraw.Draw(dummy)
    for sz in range(start_size, min_size - 1, -2):
        f = load_font(path, sz)
        box = dr.textbbox((0, 0), text, font=f)
        if box[2] - box[0] <= max_w:
            return f
    return load_font(path, min_size)


def make_board_bg(base_rgb, seed):
    y = np.linspace(0, 1, H, dtype=np.float32)[:, None]
    x = np.linspace(0, 1, W, dtype=np.float32)[None, :]
    # Subtle horizontal wood grain + gentle centre glow + edge vignette (micro-grain comes from T_WOOD_PAINT in shader)
    grain = np.sin(y * 120 + np.sin(x * 7 + seed) * 2.0) * 0.03 + np.sin(y * 290) * 0.012
    vign = 1.0 - 0.22 * ((x - 0.5) * 2.0) ** 2 - 0.18 * ((y - 0.5) * 2.0) ** 2
    fac = np.clip(vign + grain, 0.65, 1.16)[..., None]
    col = np.array(base_rgb, dtype=np.float32)[None, None, :] * fac
    return Image.fromarray(np.clip(col, 0, 255).astype(np.uint8), 'RGB')


def draw_centered(draw, text, font, cx, cy, fill):
    box = draw.textbbox((0, 0), text, font=font)
    tw, th = box[2] - box[0], box[3] - box[1]
    draw.text((cx - tw * 0.5 - box[0], cy - th * 0.5 - box[1]), text, font=font, fill=fill)


def compose_sign(bg_img, gold_mask, shadow_mask, gold_rgb):
    # Darken background slightly under drop shadow
    bg = np.asarray(bg_img, dtype=np.float32)
    sh = (np.asarray(shadow_mask, dtype=np.float32) / 255.0)[..., None]
    gm = (np.asarray(gold_mask, dtype=np.float32) / 255.0)[..., None]
    # Subtle vertical gold sheen gradient across the lettering
    y = np.linspace(0, 1, H, dtype=np.float32)[:, None, None]
    grad = 0.88 + 0.20 * np.sin(y * np.pi)
    gold = np.array(gold_rgb, dtype=np.float32)[None, None, :] * grad
    rgb = bg * (1.0 - 0.68 * sh)
    rgb = rgb * (1.0 - gm) + gold * gm
    rgba = np.zeros((H, W, 4), dtype=np.uint8)
    rgba[..., :3] = np.clip(rgb, 0, 255).astype(np.uint8)
    rgba[..., 3] = np.clip(gm[..., 0] * 255.0, 0, 255).astype(np.uint8)
    return Image.fromarray(rgba, 'RGBA')


def make_town_sign(idx, name):
    # Warm dark timber-brown storefront sign with upper/lower gold trim lines and serif gold lettering.
    bg = make_board_bg((42, 30, 22), 100 + idx)
    # Subtle bevel border on the wooden plank
    bdr = ImageDraw.Draw(bg)
    bdr.rectangle([0, 0, W - 1, 14], fill=(60, 44, 32))
    bdr.rectangle([0, H - 15, W - 1, H - 1], fill=(28, 20, 14))
    bdr.rectangle([0, 0, 12, H - 1], fill=(52, 38, 28))
    bdr.rectangle([W - 13, 0, W - 1, H - 1], fill=(30, 22, 15))

    gm = Image.new('L', (W, H), 0)
    sh = Image.new('L', (W, H), 0)
    dg, ds = ImageDraw.Draw(gm), ImageDraw.Draw(sh)

    # Double brass rule lines near top & bottom + corner rosettes
    dg.rectangle([20, 20, W - 21, 25], fill=215)
    dg.rectangle([20, H - 26, W - 21, H - 21], fill=215)
    dg.rectangle([20, 20, 25, H - 21], fill=215)
    dg.rectangle([W - 26, 20, W - 21, H - 21], fill=215)
    for cx, cy in ((34, 34), (W - 35, 34), (34, H - 35), (W - 35, H - 35)):
        dg.ellipse([cx - 6, cy - 6, cx + 6, cy + 6], fill=235)

    # Render main town name (two lines if long, e.g. PRAIRIE DU CHIEN, or single bold Georgia line)
    if len(name) >= 15:
        parts = name.rsplit(' ', 1)
        f1 = fit_font(parts[0], FONT_BOLD, W - 96, 76, 42)
        f2 = fit_font(parts[1], FONT_BOLD, W - 96, 76, 42)
        for dx, dy in ((4, 5),):
            draw_centered(ds, parts[0], f1, W * 0.5 + dx, H * 0.34 + dy, 255)
            draw_centered(ds, parts[1], f2, W * 0.5 + dx, H * 0.69 + dy, 255)
        draw_centered(dg, parts[0], f1, W * 0.5, H * 0.34, 255)
        draw_centered(dg, parts[1], f2, W * 0.5, H * 0.69, 255)
    else:
        f = fit_font(name, FONT_BOLD, W - 92, 92, 46)
        draw_centered(ds, name, f, W * 0.5 + 4, H * 0.50 + 5, 255)
        draw_centered(dg, name, f, W * 0.5, H * 0.50, 255)

    sh = sh.filter(ImageFilter.GaussianBlur(3.0))
    return compose_sign(bg, gm, sh, (238, 202, 122))


def make_village_sign(idx, fname, top_line, main_line, bot_line, bg_rgb, border_rgb, accent_rgb):
    bg = make_board_bg(bg_rgb, 200 + idx)
    gm = Image.new('L', (W, H), 0)
    sh = Image.new('L', (W, H), 0)
    dg, ds = ImageDraw.Draw(gm), ImageDraw.Draw(sh)

    # Double gold border with corner studs
    dg.rectangle([14, 14, W - 15, H - 15], outline=230, width=4)
    dg.rectangle([26, 26, W - 27, H - 27], outline=195, width=2)
    for cx, cy in ((40, 40), (W - 41, 40), (40, H - 41), (W - 41, H - 41)):
        ds.ellipse([cx - 5 + 2, cy - 5 + 2, cx + 5 + 2, cy + 5 + 2], fill=200)
        dg.ellipse([cx - 6, cy - 6, cx + 6, cy + 6], fill=245)

    # Subtle divider lines above & below the main title
    dg.line([(100, 74), (W - 100, 74)], fill=150, width=2)
    dg.line([(100, H - 72), (W - 100, H - 72)], fill=150, width=2)

    ft = fit_font(top_line, FONT_REG, W - 130, 26, 16)
    fm = fit_font(main_line, FONT_BOLD, W - 110, 76, 38)
    fb = fit_font(bot_line, FONT_REG, W - 130, 26, 16)

    draw_centered(ds, top_line, ft, W * 0.5 + 2, 50 + 2, 220)
    draw_centered(ds, main_line, fm, W * 0.5 + 4, 128 + 4, 255)
    draw_centered(ds, bot_line, fb, W * 0.5 + 2, 204 + 2, 220)

    draw_centered(dg, top_line, ft, W * 0.5, 50, 225)
    draw_centered(dg, main_line, fm, W * 0.5, 128, 255)
    draw_centered(dg, bot_line, fb, W * 0.5, 204, 225)

    sh = sh.filter(ImageFilter.GaussianBlur(2.5))
    return compose_sign(bg, gm, sh, accent_rgb)


if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    for i, name in enumerate(TOWN_NAMES):
        img = make_town_sign(i, name)
        p = os.path.join(OUT, f'town_{i:02d}.png')
        img.save(p, optimize=True)
        print(f'town_{i:02d}.png ({os.path.getsize(p):,} B): {name}')
    for i, entry in enumerate(VILLAGE_SIGNS):
        fname = entry[0]
        img = make_village_sign(i, *entry)
        p = os.path.join(OUT, f'{fname}.png')
        img.save(p, optimize=True)
        print(f'{fname}.png ({os.path.getsize(p):,} B): {entry[2]}')
