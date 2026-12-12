# Generates the Winter Postcards 2 Christmas postcard icon:
#   - src/icon.ico      : Windows multi-resolution icon (16, 24, 32, 48, 64, 128 as 32-bit BGRA DIB; 256 as RGBA PNG)
#   - textures/icon.png : 512 x 512 RGBA master icon for macOS (.icns) and Linux packages
# Usage: python tools/make_icon.py
import io
import math
import os
import struct
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ICO_OUT = os.path.join(ROOT, "src", "icon.ico")
PNG_OUT = os.path.join(ROOT, "textures", "icon.png")


def rounded_mask(size: int, box, radius: float) -> Image.Image:
    m = Image.new("L", (size, size), 0)
    d = ImageDraw.Draw(m)
    d.rounded_rectangle(box, radius=radius, fill=255)
    return m


def add_radial_glow(canvas: Image.Image, cx: float, cy: float, radius: float, rgb, strength: float = 1.0):
    if radius <= 1.0:
        return
    w, h = canvas.size
    x0 = max(0, int(math.floor(cx - radius)))
    y0 = max(0, int(math.floor(cy - radius)))
    x1 = min(w, int(math.ceil(cx + radius)) + 1)
    y1 = min(h, int(math.ceil(cy + radius)) + 1)
    if x1 <= x0 or y1 <= y0:
        return
    yy, xx = np.mgrid[y0:y1, x0:x1]
    dist = np.sqrt((xx - cx) ** 2 + (yy - cy) ** 2) / radius
    falloff = np.clip(1.0 - dist, 0.0, 1.0) ** 2.2 * strength

    arr = np.asarray(canvas, dtype=np.float32).copy()
    patch = arr[y0:y1, x0:x1]
    alpha = patch[:, :, 3:4] / 255.0
    glow = np.zeros_like(patch[:, :, :3])
    glow[:, :, 0] = rgb[0]
    glow[:, :, 1] = rgb[1]
    glow[:, :, 2] = rgb[2]
    # Screen-like additive warm glow where card is opaque
    patch[:, :, :3] = np.clip(patch[:, :, :3] + glow * falloff[:, :, None] * alpha, 0.0, 255.0)
    arr[y0:y1, x0:x1] = patch
    canvas.paste(Image.fromarray(arr.astype(np.uint8), "RGBA"))


def draw_star(draw: ImageDraw.ImageDraw, cx: float, cy: float, r_outer: float, r_inner: float, points: int, fill):
    pts = []
    for k in range(points * 2):
        ang = -math.pi / 2.0 + k * math.pi / points
        r = r_outer if (k % 2 == 0) else r_inner
        pts.append((cx + math.cos(ang) * r, cy + math.sin(ang) * r))
    draw.polygon(pts, fill=fill)


def render_master_icon(target_px: int) -> Image.Image:
    """Renders the Christmas Winter Postcard icon with size-tuned detail so both 16x16 and 256x256 are crisp."""
    tiny = target_px <= 24
    small = target_px <= 40
    S = 1024  # 4x+ supersampled working canvas

    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))

    # Card bounds (wider margin at large sizes for soft drop shadow; fuller fill at 16-24 px for taskbar legibility)
    pad = int(S * (0.045 if tiny else (0.065 if small else 0.085)))
    card_box = [pad, pad, S - pad, S - pad]
    rad = S * (0.19 if tiny else 0.175)

    # 1. Soft drop shadow behind postcard badge
    if not tiny:
        sh = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        sd = ImageDraw.Draw(sh)
        sh_off = int(S * 0.022)
        sd.rounded_rectangle(
            [card_box[0] + sh_off // 2, card_box[1] + sh_off, card_box[2] + sh_off // 2, card_box[3] + sh_off],
            radius=rad,
            fill=(6, 12, 24, 155),
        )
        sh = sh.filter(ImageFilter.GaussianBlur(radius=S * 0.028))
        img = Image.alpha_composite(img, sh)

    # 2. Cream cardstock base + diagonal festive crimson & pine-green holiday airmail stripes
    card_mask = rounded_mask(S, card_box, rad)
    yy, xx = np.mgrid[0:S, 0:S]
    cream = np.zeros((S, S, 4), dtype=np.uint8)
    cream[:, :, 0] = 250
    cream[:, :, 1] = 242
    cream[:, :, 2] = 224
    cream[:, :, 3] = 255

    stripe_period = S * (0.19 if tiny else 0.135)
    phase = ((xx + yy * 0.85) / stripe_period) % 1.0
    red_m = phase < 0.28
    grn_m = (phase >= 0.50) & (phase < 0.78)
    cream[red_m, 0], cream[red_m, 1], cream[red_m, 2] = 198, 30, 42
    cream[grn_m, 0], cream[grn_m, 1], cream[grn_m, 2] = 28, 106, 60

    rim_img = Image.fromarray(cream, "RGBA")
    card_layer = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    card_layer.paste(rim_img, (0, 0), card_mask)

    # Inner cream mat + burnished gold-leaf frame around the winter scene
    border_w = int(S * (0.068 if tiny else 0.056))
    mat_w = int(S * (0.022 if tiny else 0.024))
    mat_box = [card_box[0] + border_w, card_box[1] + border_w, card_box[2] - border_w, card_box[3] - border_w]
    mat_rad = max(24.0, rad - border_w * 0.82)
    cd = ImageDraw.Draw(card_layer)
    cd.rounded_rectangle(mat_box, radius=mat_rad, fill=(252, 246, 232, 255))

    gold_w = max(8, int(S * (0.018 if tiny else 0.013)))
    scene_box = [mat_box[0] + mat_w, mat_box[1] + mat_w, mat_box[2] - mat_w, mat_box[3] - mat_w]
    scene_rad = max(18.0, mat_rad - mat_w * 0.82)

    # 3. Inner Winter Scene (Starry Midnight Sky + Emerald Aurora + Rolling Snow Hills + Lit Cabin + Christmas Tree)
    sx0, sy0, sx1, sy1 = scene_box
    sw, sh_h = sx1 - sx0, sy1 - sy0
    vy = np.clip((yy - sy0) / max(float(sh_h), 1.0), 0.0, 1.0)
    vx = np.clip((xx - sx0) / max(float(sw), 1.0), 0.0, 1.0)

    # Rich winter twilight-to-midnight sapphire gradient
    sky = np.zeros((S, S, 4), dtype=np.float32)
    t1 = np.clip(vy / 0.58, 0.0, 1.0)
    sky[:, :, 0] = (1.0 - t1) * 9.0 + t1 * 28.0
    sky[:, :, 1] = (1.0 - t1) * 20.0 + t1 * 68.0
    sky[:, :, 2] = (1.0 - t1) * 52.0 + t1 * 124.0
    sky[:, :, 3] = 255.0

    # Soft northern lights (aurora) ribbon sweeping gently across upper-right sky
    aurora_center = 0.24 + 0.08 * np.sin((vx - 0.15) * 4.6) - 0.05 * vx
    aurora_band = np.exp(-(((vy - aurora_center) / np.where(vy < aurora_center, 0.13, 0.055)) ** 2))
    aurora_rays = 0.72 + 0.28 * np.sin(vx * 28.0 + np.sin(vx * 7.0) * 1.5)
    aurora_mask = aurora_band * aurora_rays * np.clip(1.0 - vy * 1.55, 0.0, 1.0) * (0.55 if tiny else 0.78)
    sky[:, :, 0] += aurora_mask * 26.0
    sky[:, :, 1] += aurora_mask * 165.0
    sky[:, :, 2] += aurora_mask * 125.0

    scene_img = Image.fromarray(np.clip(sky, 0.0, 255.0).astype(np.uint8), "RGBA")
    sd = ImageDraw.Draw(scene_img)

    # Crisp twinkling stars & gentle snow flurries in the night sky
    if not tiny:
        stars = [
            (0.16, 0.15, 0.012), (0.76, 0.14, 0.016), (0.86, 0.27, 0.011),
            (0.58, 0.11, 0.010), (0.28, 0.28, 0.009), (0.67, 0.24, 0.012),
            (0.84, 0.41, 0.009), (0.14, 0.37, 0.008),
        ]
        for ux, uy, sr in stars:
            px, py = sx0 + ux * sw, sy0 + uy * sh_h
            rr = S * sr
            draw_star(sd, px, py, rr * 1.7, rr * 0.42, 4, (255, 250, 232, 235))

    # Distant blue-shadowed snow hill (right-to-left)
    hill_back = []
    for i in range(41):
        u = i / 40.0
        hx = sx0 + u * sw
        hy = sy0 + sh_h * (0.67 - 0.09 * math.sin(u * math.pi * 0.95 - 0.35) - 0.05 * u)
        hill_back.append((hx, hy))
    hill_back += [(sx1, sy1), (sx0, sy1)]
    sd.polygon(hill_back, fill=(176, 204, 236, 255))

    # Cozy warm-lit Christmas cabin tucked on the right snowy slope (for >= 32 px; clean snow silhouette at 16-24 px)
    if not tiny:
        cx = sx0 + sw * 0.735
        cy = sy0 + sh_h * 0.615
        cw = sw * 0.21
        ch = sh_h * 0.145
        # Chimney + warm curl of smoke
        chx = cx + cw * 0.26
        sd.rectangle([chx - cw * 0.07, cy - ch * 1.32, chx + cw * 0.07, cy - ch * 0.65], fill=(104, 54, 44, 255))
        for sk in range(4):
            su = sk / 3.0
            spx = chx + cw * (0.04 + 0.18 * su)
            spy = cy - ch * (1.44 + 0.48 * su)
            sr = cw * (0.07 + 0.07 * su)
            sd.ellipse([spx - sr, spy - sr * 0.75, spx + sr, spy + sr * 0.75], fill=(220, 232, 248, int(150 * (1.0 - su * 0.65))))
        # Timber walls
        sd.rectangle([cx - cw * 0.46, cy - ch * 0.68, cx + cw * 0.46, cy + ch * 0.15], fill=(96, 56, 34, 255))
        # Glowing golden cottage window with mullions
        wx0, wy0, wx1, wy1 = cx - cw * 0.24, cy - ch * 0.48, cx + cw * 0.24, cy - ch * 0.08
        sd.rounded_rectangle([wx0, wy0, wx1, wy1], radius=4, fill=(255, 206, 88, 255))
        sd.line([(cx, wy0), (cx, wy1)], fill=(92, 52, 30, 255), width=max(3, int(S * 0.006)))
        sd.line([(wx0, (wy0 + wy1) * 0.5), (wx1, (wy0 + wy1) * 0.5)], fill=(92, 52, 30, 255), width=max(3, int(S * 0.006)))
        # Thick snow-laden gable roof
        roof_pts = [
            (cx - cw * 0.58, cy - ch * 0.62),
            (cx, cy - ch * 1.22),
            (cx + cw * 0.58, cy - ch * 0.62),
        ]
        sd.polygon(roof_pts, fill=(64, 38, 26, 255))
        sd.line(
            [(cx - cw * 0.58, cy - ch * 0.64), (cx, cy - ch * 1.24), (cx + cw * 0.58, cy - ch * 0.64)],
            fill=(246, 250, 255, 255),
            width=max(8, int(S * 0.022)),
            joint="curve",
        )
        add_radial_glow(scene_img, cx, (wy0 + wy1) * 0.5, cw * 0.85, (255, 175, 60), 0.52)
        sd = ImageDraw.Draw(scene_img)

    # Foreground crisp sunlit snowdrift sweeping across bottom
    hill_fg = []
    for i in range(41):
        u = i / 40.0
        hx = sx0 + u * sw
        hy = sy0 + sh_h * (0.76 + 0.055 * math.sin(u * math.pi * 1.25 + 0.4) - 0.03 * (1.0 - u))
        hill_fg.append((hx, hy))
    hill_fg += [(sx1, sy1), (sx0, sy1)]
    sd.polygon(hill_fg, fill=(238, 246, 255, 255))
    # Subtle soft highlight crest along foreground snowdrift
    sd.line(hill_fg[:41], fill=(255, 255, 255, 235), width=max(5, int(S * 0.011)))

    # 4. Hero Decorated Christmas Fir Tree (centered slightly left at 0.39 on large sizes, centered 0.48 on tiny 16-24 px)
    tx = sx0 + sw * (0.48 if tiny else 0.40)
    ty_top = sy0 + sh_h * (0.19 if tiny else 0.185)
    ty_bot = sy0 + sh_h * (0.83 if tiny else 0.825)
    th = ty_bot - ty_top
    tw = sw * (0.64 if tiny else 0.52)

    # Sturdy trunk + soft blue contact shadow on the snow
    sd.ellipse(
        [tx - tw * 0.36, ty_bot - th * 0.04, tx + tw * 0.38, ty_bot + th * 0.08],
        fill=(168, 196, 230, 210),
    )
    sd.rounded_rectangle(
        [tx - tw * 0.075, ty_bot - th * 0.09, tx + tw * 0.075, ty_bot + th * 0.03],
        radius=6,
        fill=(88, 50, 28, 255),
    )

    # Layered evergreen tiers with rich pine shading and frosted snow tips
    tiers = 3 if tiny else 4
    for t_idx in range(tiers - 1, -1, -1):
        frac0 = t_idx / float(tiers)
        frac1 = (t_idx + 1.18) / float(tiers + 0.18)
        y_apex = ty_top + th * (frac0 * 0.72)
        y_base = ty_top + th * (0.24 + frac1 * 0.68)
        half_w = tw * (0.20 + 0.32 * frac1)

        # Scalloped bottom bough arc
        scallops = 5 if tiny else 7
        poly = [(tx, y_apex)]
        for k in range(scallops + 1):
            u = k / float(scallops)
            bx = tx - half_w + 2.0 * half_w * u
            sag = math.sin(u * math.pi) * th * 0.038 + (0.016 * th if (k % 2 == 1) else -0.008 * th)
            poly.append((bx, y_base + sag))

        # Deep pine base + sunlit left highlight half
        grn_dark = (18, 82, 44, 255)
        grn_lit = (32, 122, 64, 255)
        sd.polygon(poly, fill=grn_dark)
        left_poly = [(tx, y_apex)] + [p for p in poly[1:] if p[0] <= tx + half_w * 0.12] + [(tx + half_w * 0.08, y_base)]
        if len(left_poly) >= 3:
            sd.polygon(left_poly, fill=grn_lit)

        # Crisp white snow cushions resting on the outer bough tips
        snow_w = max(6, int(S * (0.018 if tiny else 0.014)))
        sd.line([poly[1], poly[2]], fill=(244, 250, 255, 245), width=snow_w)
        sd.line([poly[-2], poly[-1]], fill=(236, 245, 255, 245), width=snow_w)

    # Warm golden tinsel garland draped across the tree
    if not tiny:
        garland_arcs = [
            (0.37, 0.17, 0.44, 0.24),
            (0.54, 0.26, 0.63, 0.34),
            (0.72, 0.35, 0.81, 0.43),
        ]
        for yL, wL, yR, wR in garland_arcs:
            pts = []
            for k in range(17):
                u = k / 16.0
                gx = tx - tw * wL + tw * (wL + wR) * u
                gy = ty_top + th * (yL + (yR - yL) * u + 0.045 * math.sin(u * math.pi))
                pts.append((gx, gy))
            sd.line(pts, fill=(246, 198, 78, 235), width=max(5, int(S * 0.009)))

    # Glowing Christmas ornaments (ruby red, warm gold, icy cyan)
    orn_r = S * (0.032 if tiny else 0.022)
    ornaments = (
        [
            (-0.12, 0.44, (228, 38, 48)),
            ( 0.13, 0.56, (250, 198, 62)),
            (-0.18, 0.72, (250, 198, 62)),
            ( 0.16, 0.77, (228, 38, 48)),
        ]
        if tiny
        else [
            (-0.08, 0.35, (232, 40, 50)),
            ( 0.11, 0.43, (252, 204, 72)),
            (-0.16, 0.54, (252, 204, 72)),
            ( 0.03, 0.58, (110, 222, 250)),
            ( 0.19, 0.64, (232, 40, 50)),
            (-0.22, 0.73, (232, 40, 50)),
            (-0.03, 0.77, (252, 204, 72)),
            ( 0.23, 0.80, (252, 204, 72)),
        ]
    )
    for ox, oy, ocol in ornaments:
        px = tx + tw * ox
        py = ty_top + th * oy
        add_radial_glow(scene_img, px, py, orn_r * 2.4, ocol, 0.42)
        sd = ImageDraw.Draw(scene_img)
        sd.ellipse([px - orn_r, py - orn_r, px + orn_r, py + orn_r], fill=(*ocol, 255))
        # Glossy white catchlight dot
        hr = orn_r * 0.34
        sd.ellipse([px - orn_r * 0.45, py - orn_r * 0.45, px - orn_r * 0.45 + hr * 2, py - orn_r * 0.45 + hr * 2], fill=(255, 252, 242, 235))

    # Radiant 8-point Bethlehem Christmas Star crowning the fir tree
    star_y = ty_top - th * 0.02
    star_r = S * (0.095 if tiny else 0.076)
    add_radial_glow(scene_img, tx, star_y, star_r * 2.35, (255, 214, 92), 0.85)
    sd = ImageDraw.Draw(scene_img)
    if not tiny:
        draw_star(sd, tx, star_y, star_r * 0.78, star_r * 0.22, 4, (246, 188, 54, 230))
    draw_star(sd, tx, star_y, star_r, star_r * 0.34, 4, (255, 236, 128, 255))
    sd.ellipse([tx - star_r * 0.22, star_y - star_r * 0.22, tx + star_r * 0.22, star_y + star_r * 0.22], fill=(255, 253, 238, 255))

    # Gentle falling snowflakes inside the scene
    if not tiny:
        flakes = [
            (0.18, 0.24, 0.008), (0.62, 0.33, 0.009), (0.85, 0.20, 0.007),
            (0.22, 0.52, 0.008), (0.56, 0.48, 0.007), (0.88, 0.50, 0.008),
            (0.68, 0.76, 0.009), (0.14, 0.70, 0.007),
        ]
        for fx, fy, fr in flakes:
            px, py, rr = sx0 + fx * sw, sy0 + fy * sh_h, S * fr
            sd.ellipse([px - rr, py - rr, px + rr, py + rr], fill=(255, 255, 255, 225))

    # Paste rounded winter scene into postcard mat + draw burnished gold-leaf inner frame
    scene_mask = rounded_mask(S, scene_box, scene_rad)
    card_layer.paste(scene_img, (0, 0), scene_mask)
    cd = ImageDraw.Draw(card_layer)
    cd.rounded_rectangle(scene_box, radius=scene_rad, outline=(218, 174, 68, 255), width=gold_w)
    cd.rounded_rectangle(
        [scene_box[0] - 2, scene_box[1] - 2, scene_box[2] + 2, scene_box[3] + 2],
        radius=scene_rad + 2,
        outline=(132, 92, 28, 170),
        width=max(2, gold_w // 4),
    )
    cd.rounded_rectangle(card_box, radius=rad, outline=(90, 56, 34, 210), width=max(4, int(S * 0.006)))

    # 5. Festive Holly Leaf & Crimson Winterberry Accent on bottom-right corner (for >= 32 px)
    if not tiny:
        hx = scene_box[2] - S * 0.035
        hy = scene_box[3] - S * 0.035
        for ang_deg, flip in [(-152, 1.0), (-106, -1.0)]:
            ang = math.radians(ang_deg)
            leaf_len = S * 0.115
            leaf_w = S * 0.044
            dx, dy = math.cos(ang), math.sin(ang)
            nx, ny = -dy * flip, dx * flip
            lpts = [
                (hx, hy),
                (hx + dx * leaf_len * 0.35 + nx * leaf_w, hy + dy * leaf_len * 0.35 + ny * leaf_w),
                (hx + dx * leaf_len * 0.68 + nx * leaf_w * 0.82, hy + dy * leaf_len * 0.68 + ny * leaf_w * 0.82),
                (hx + dx * leaf_len, hy + dy * leaf_len),
                (hx + dx * leaf_len * 0.68 - nx * leaf_w * 0.72, hy + dy * leaf_len * 0.68 - ny * leaf_w * 0.72),
                (hx + dx * leaf_len * 0.35 - nx * leaf_w * 0.85, hy + dy * leaf_len * 0.35 - ny * leaf_w * 0.85),
            ]
            cd.polygon(lpts, fill=(24, 112, 52, 255), outline=(12, 62, 28, 255))
            cd.line([(hx, hy), (hx + dx * leaf_len * 0.86, hy + dy * leaf_len * 0.86)], fill=(122, 198, 118, 210), width=max(3, int(S * 0.005)))

        berry_r = S * 0.025
        for bx_off, by_off in [(-0.022, -0.006), (0.008, -0.024), (0.006, 0.012)]:
            bx, by = hx + S * bx_off, hy + S * by_off
            cd.ellipse([bx - berry_r, by - berry_r, bx + berry_r, by + berry_r], fill=(214, 24, 36, 255), outline=(112, 10, 18, 255), width=3)
            cd.ellipse(
                [bx - berry_r * 0.48, by - berry_r * 0.48, bx - berry_r * 0.06, by - berry_r * 0.06],
                fill=(255, 224, 224, 235),
            )

    out = Image.alpha_composite(img, card_layer)
    out = out.resize((target_px, target_px), Image.Resampling.LANCZOS)
    if target_px <= 48:
        # Gentle crispness boost on small taskbar/list icons without touching alpha fringes
        rgb = out.convert("RGB").filter(ImageFilter.UnsharpMask(radius=0.8, percent=55, threshold=2))
        r, g, b = rgb.split()
        out = Image.merge("RGBA", (r, g, b, out.split()[3]))
    return out


def encode_dib_entry(im: Image.Image) -> bytes:
    """Encodes an RGBA image (< 256 px) as a standard Windows 32-bit BGRA BITMAPINFOHEADER + XOR + AND mask."""
    w, h = im.size
    arr = np.asarray(im.convert("RGBA"), dtype=np.uint8)
    # Bottom-up rows for DIB
    flipped = arr[::-1, :, :]
    bgra = np.empty_like(flipped)
    bgra[:, :, 0] = flipped[:, :, 2]
    bgra[:, :, 1] = flipped[:, :, 1]
    bgra[:, :, 2] = flipped[:, :, 0]
    bgra[:, :, 3] = flipped[:, :, 3]
    xor_bytes = bgra.tobytes()

    # 1-bit AND mask: rows padded to 32-bit DWORD boundaries (1 = transparent where alpha == 0)
    row_bytes = ((w + 31) // 32) * 4
    and_mask = bytearray(row_bytes * h)
    trans = (flipped[:, :, 3] == 0)
    for y in range(h):
        base = y * row_bytes
        for x in range(w):
            if trans[y, x]:
                and_mask[base + (x >> 3)] |= (0x80 >> (x & 7))

    bih = struct.pack(
        "<IiiHHIIiiII",
        40,                         # biSize
        w,                          # biWidth
        h * 2,                      # biHeight (XOR + AND)
        1,                          # biPlanes
        32,                         # biBitCount
        0,                          # biCompression (BI_RGB)
        len(xor_bytes) + len(and_mask),
        0, 0, 0, 0,
    )
    return bih + xor_bytes + bytes(and_mask)


def encode_png_entry(im: Image.Image) -> bytes:
    buf = io.BytesIO()
    im.save(buf, format="PNG", optimize=True)
    return buf.getvalue()


def write_ico(path: str, sizes):
    entries = []
    for sz in sizes:
        im = render_master_icon(sz)
        payload = encode_png_entry(im) if sz >= 256 else encode_dib_entry(im)
        entries.append((sz, payload))

    count = len(entries)
    header = struct.pack("<HHH", 0, 1, count)  # Reserved=0, Type=1 (ICON), Count
    offset = 6 + 16 * count
    directory = bytearray()
    blobs = bytearray()
    for sz, payload in entries:
        bw = 0 if sz >= 256 else sz
        bh = 0 if sz >= 256 else sz
        directory += struct.pack("<BBBBHHII", bw, bh, 0, 0, 1, 32, len(payload), offset)
        blobs += payload
        offset += len(payload)

    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(header + bytes(directory) + bytes(blobs))


def main():
    sizes = [16, 24, 32, 48, 64, 128, 256]
    write_ico(ICO_OUT, sizes)
    master_512 = render_master_icon(512)
    os.makedirs(os.path.dirname(PNG_OUT), exist_ok=True)
    master_512.save(PNG_OUT, format="PNG", optimize=True)
    print(f"Wrote {ICO_OUT} ({os.path.getsize(ICO_OUT):,} bytes, sizes={sizes})")
    print(f"Wrote {PNG_OUT} ({os.path.getsize(PNG_OUT):,} bytes, 512x512)")


if __name__ == "__main__":
    main()
