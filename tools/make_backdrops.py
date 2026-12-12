# Prepares the photographic backdrops (src/render/backdrop.hpp) from public-domain photographs:
# crops and scales each source, finds its skyline and writes
#   textures/backdrops/<name>_c.jpg   colour
#   textures/backdrops/<name>_m.jpg   mask: white = the photograph, black = the procedural sky shows through
# Sources (downloaded by tools/fetch-backdrops.ps1 into textures/backdrops/source, not tracked) and their licences
# are listed in textures/backdrops/SOURCES.md. Needs Python 3 with Pillow and NumPy (development only: the outputs
# are committed and embedded into the executables).
# Usage: python tools/make_backdrops.py [name ...]
import os
import sys

import numpy as np
from PIL import Image, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'textures', 'backdrops', 'source')
OUT = os.path.join(ROOT, 'textures', 'backdrops')

# name: source file, crop box (left, top, right, bottom) in source pixels, output width, skyline search options.
#   sky_tol: colour distance (0..1) a pixel may stray from the sky above it; sky_rows: rows that are surely sky.
#   sky: False keeps the photograph's own sky (mask all white).
BACKDROPS = {
    'mcdonald': dict(src='mcdonald_feb.jpg', crop=(0, 0, 3840, 900), width=2560, sky_tol=.075, sky_rows=60, smooth=7),
    'arctic': dict(src='arctic_clouds3.jpg', crop=(0, 0, 3840, 1360), width=2560, sky=False),
    'zion': dict(src='zion_spring.jpg', crop=(0, 0, 3840, 1634), width=2560, sky_tol=.06, sky_rows=80, smooth=5),
    # Plate 21 (downtown Trempealeau): the river and the bluffs beyond the end of Main Street, a hybrid (see
    # trempealeau()). 2000 x 600 output pixels cover card columns 300-1300 and rows 0-300 (scale .5); the frozen
    # river's far shore lands on card row 193, just above the lens horizon.
    'trempealeau': dict(builder='trempealeau', src='trempealeau_refuge.jpg', width=2000, height=600, waterline=386,
                        stretch=2.6, prow=1.1, prow_x=1450, prow_w=190, river_stretch=1.5,
                        sky_tol=.035, sky_rows=60, smooth=9, erode=6),
    # The Lower Falls from Lookout Point in winter: the whole card but the spur in front (photo-first, like the
    # original's plates). The falls and the river are animated by the sky shader.
    'yellowstone': dict(src='yellowstone_lookout.jpg', crop=(0, 0, 3840, 1800), width=2560, sky=False,
                        # Tight active falling-water curtain strictly below the rock lip (y>=909 in 3840x1800) & inside ice walls
                        falls=[[(1980, 909), (2064, 912), (2067, 990), (2061, 1080), (2052, 1260), (2031, 1380),
                                (1869, 1380), (1869, 1230), (1882, 1080), (1920, 1012), (1956, 954)]],
                        # Exact S-bend open-water river channel hugging only dark water & rapids (clear of snowbanks/shore ice)
                        river=[[(1947, 1388), (1893, 1443), (1857, 1476), (1890, 1508), (1852, 1563),
                                (1822, 1623), (1794, 1688), (1762, 1752), (1743, 1800),
                                (1632, 1800), (1665, 1748), (1702, 1713), (1680, 1665), (1632, 1617),
                                (1641, 1563), (1692, 1518), (1767, 1485), (1845, 1464), (1878, 1434), (1893, 1388)]]),
    # Session 10 backdrops (public domain / CC0):
    # 6  plate 5 (canyon overlook at night): Zion canyon walls in snow, moonlit against pure black night sky
    'zion_overlook': dict(src='zion_towers.jpg', crop=(0, 120, 3688, 1340), width=2048,
                          mode='flood', flood_lum=.42, flood_std=.045, flood_br=-.05, erode=2),
    # 7  plate 16 (Grand Canyon rim at sunset): winter-solstice sunset over the canyon (keeps dramatic sunset clouds)
    'grand_canyon': dict(src='grand_canyon_solstice.jpg', crop=(0, 0, 2500, 1080), width=2048, sky=False),
    # 8  plate 18 (Joshua Tree at dusk): desert twilight sky and distant desert hills (right half, clear of foreground tree)
    'joshua_tree': dict(src='joshua_tree_sunset.jpg', crop=(1680, 100, 3840, 1460), width=2048, sky=False),
    # 9  plate 19 (salt flats under Milky Way): low Death Valley mountain range, procedural Milky Way above skyline
    'death_valley': dict(src='death_valley_dusk.jpg', crop=(0, 820, 3420, 1650), width=2048, sky_tol=.08, sky_rows=80, smooth=7),
    # 10 plates 11, 25 (Mountain Avenue / Lantern Market): towering snow-clad Mount Rainier peak closing the vista
    'rainier_peak': dict(src='rainier_winter.jpg', crop=(0, 100, 3840, 2500), width=2048, sky_tol=.07, sky_rows=80, smooth=7),
    # 11 plates 2, 29, 24, 17 (forest clearings & Evergreen Station): Mount Robson snowy alpine massif above forest
    'robson_ridge': dict(src='robson_snow.jpg', crop=(0, 80, 2340, 1220), width=2048,
                         mode='flood', flood_lum=.30, flood_std=.020, flood_br=.09, erode=2),
    # 12 plates 14, 20 (Lighthouse & Lake Superior): Pictured Rocks wooded Lake Superior headland above waterline
    'superior_shore': dict(src='pictured_rocks.jpg', crop=(0, 380, 3311, 1340), width=2048, sky_tol=.06, sky_rows=80, smooth=6),
    # 13 plates 4, 26, 10, 28, 31, 13, 30: steep snow-dusted alpine crest above winter evergreens
    'alpine_crest': dict(src='alpine_crest.jpg', crop=(0, 740, 3840, 2200), width=2048,
                         mode='flood', flood_lum=.05, flood_std=.018, flood_br=-.2, erode=2),
    # 15 plate 33 (Santa's Workshop window view): snow-laden frozen evergreen forest winter wonderland (CC0 Unsplash)
    'winter_wonderland': dict(src='winter_wonderland.jpg', crop=(0, 80, 1600, 980), width=1600, sky=False),
}


def skyline_mask(img, sky_tol, sky_rows, smooth):
    a = np.asarray(img, dtype=np.float32) / 255.0
    h, w, _ = a.shape
    ref = a[:sky_rows].mean(axis=0)                       # per column
    line = np.full(w, h, dtype=np.float32)
    cur = ref.copy()
    alive = np.ones(w, dtype=bool)
    for y in range(h):
        c = a[y]
        d = np.sqrt(((c - cur) ** 2).sum(axis=1))
        stop = alive & (d > sky_tol) & (y >= sky_rows // 2)
        line[stop] = y
        alive &= ~stop
        cur = np.where(alive[:, None], cur * .9 + c * .1, cur)   # the sky darkens or warms slowly down the column
        if not alive.any():
            break
    # Median over neighbouring columns removes single-column leaks through haze; a closing (rolling max, then min)
    # removes narrow upward spikes where a column stopped early in a cloud; then a light blur.
    k = smooth
    pad = np.pad(line, k, mode='edge')
    line = np.array([np.median(pad[i:i + 2 * k + 1]) for i in range(w)], dtype=np.float32)
    c = max(3, w // 100)
    pad = np.pad(line, c, mode='edge')
    line = np.array([pad[i:i + 2 * c + 1].max() for i in range(w)], dtype=np.float32)
    pad = np.pad(line, c, mode='edge')
    line = np.array([pad[i:i + 2 * c + 1].min() for i in range(w)], dtype=np.float32)
    rows = np.arange(h, dtype=np.float32)[:, None]
    m = np.clip((rows - line[None, :] + 1.0) / 2.5, 0, 1)    # a 2-3 pixel feather at the skyline
    return Image.fromarray((m * 255).astype(np.uint8), 'L')


def flood_sky_mask(img, lum_min, std_max, br_min, erode=2):
    """Flood-fills smooth cloudy or gradient skies from the top edge, so bright/patchy clouds are cleanly removed
    right down to the jagged mountain ridgeline without eroding textured snow below it."""
    from collections import deque
    # Work at half resolution for fast BFS, then scale mask smoothly back up.
    w0, h0 = img.size
    sw, sh = max(1, w0 // 2), max(1, h0 // 2)
    a = np.asarray(img.resize((sw, sh), Image.LANCZOS), dtype=np.float32) / 255.0
    lum = .2126 * a[..., 0] + .7152 * a[..., 1] + .0722 * a[..., 2]
    # 5x5 local std via box filter
    p = np.pad(lum, 2, mode='edge')
    s1 = np.zeros_like(lum); s2 = np.zeros_like(lum)
    for dy in range(5):
        for dx in range(5):
            v = p[dy:dy + sh, dx:dx + sw]
            s1 += v; s2 += v * v
    std = np.sqrt(np.maximum(s2 / 25.0 - (s1 / 25.0) ** 2, 0.0))
    br = a[..., 2] - a[..., 0]
    cand = (lum >= lum_min) & (std <= std_max) & (br >= br_min)
    cand[0, :] = True
    sky = np.zeros((sh, sw), dtype=bool)
    q = deque()
    for x in range(sw):
        sky[0, x] = True
        q.append((0, x))
    while q:
        y, x = q.popleft()
        for ny, nx in ((y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1)):
            if 0 <= ny < sh and 0 <= nx < sw and not sky[ny, nx] and cand[ny, nx]:
                sky[ny, nx] = True
                q.append((ny, nx))
    # Keep only the land/mountain connected to the bottom edge (drops any floating cloud islands).
    land = ~sky
    keep = np.zeros_like(land)
    q2 = deque()
    for x in range(sw):
        if land[sh - 1, x]:
            keep[sh - 1, x] = True
            q2.append((sh - 1, x))
    while q2:
        y, x = q2.popleft()
        for ny, nx in ((y - 1, x), (y + 1, x), (y, x - 1), (y, x + 1)):
            if 0 <= ny < sh and 0 <= nx < sw and not keep[ny, nx] and land[ny, nx]:
                keep[ny, nx] = True
                q2.append((ny, nx))
    cover = keep.astype(np.uint8) * 255
    m = Image.fromarray(cover, 'L').resize((w0, h0), Image.BILINEAR)
    if erode > 0:
        m = m.filter(ImageFilter.MinFilter(erode * 2 + 1))
    return m.filter(ImageFilter.GaussianBlur(1.2))


def poly_mask(size, polys, scale, crop, feather):
    from PIL import ImageDraw
    m = Image.new('L', size, 0)
    d = ImageDraw.Draw(m)
    for p in polys:
        d.polygon([((x - crop[0]) * scale, (y - crop[1]) * scale) for x, y in p], fill=255)
    return m.filter(ImageFilter.GaussianBlur(feather)) if feather else m


def trempealeau(cfg):
    """A hybrid: the US Fish and Wildlife Service's winter photograph from the Trempealeau refuge across the frozen
    Mississippi to the Minnesota bluffs (Great River Bluffs, where Queen's and King's Bluffs stand), with the bluffs
    stretched about three times taller and the prow toward the right (Queen's Bluff) taller still, for drama. The
    observation deck's telescope in front of the far shore is painted out first."""
    a = np.asarray(Image.open(os.path.join(SRC, cfg['src'])).convert('RGB'), dtype=np.float32)
    # Paint out the telescope (columns 1070-1235 from row 425) with the shore and ice 170 px to its left.
    a[425:700, 1070:1235] = a[425:700, 900:1065]
    for k in range(12):   # feather the seams
        w = (k + 1) / 13
        a[425:700, 1070 + k] = a[425:700, 1070 + k] * w + a[425:700, 1069] * (1 - w)
        a[425:700, 1234 - k] = a[425:700, 1234 - k] * w + a[425:700, 1235] * (1 - w)
    sh, sw, _ = a.shape
    Wc, Hc, water = cfg['width'], cfg['height'], cfg['waterline']
    ws, river_end = 464.0, 660.0                      # source waterline (the far shore's foot), the deck rail
    hs = sw / Wc                                      # source pixels per output pixel
    xs = np.arange(Wc, dtype=np.float32) * hs
    k = cfg['stretch'] + cfg['prow'] * np.exp(-((xs - cfg['prow_x']) / cfg['prow_w']) ** 2)
    ys = np.arange(Hc, dtype=np.float32)[:, None]
    sy = np.where(ys < water, ws - (water - ys) * hs / k[None, :], ws + (ys - water) * hs / cfg['river_stretch'])
    sy = np.clip(sy, 0, river_end)
    sx = np.broadcast_to(xs[None, :], sy.shape)
    x0 = np.floor(sx).astype(int).clip(0, sw - 2); y0 = np.floor(sy).astype(int).clip(0, sh - 2)
    fx = (sx - x0)[..., None]; fy = (sy - y0)[..., None]
    out = (a[y0, x0] * (1 - fx) * (1 - fy) + a[y0, x0 + 1] * fx * (1 - fy) + a[y0 + 1, x0] * (1 - fx) * fy + a[y0 + 1, x0 + 1] * fx * fy)
    return Image.fromarray(out.clip(0, 255).astype(np.uint8))


def make(name, cfg):
    if cfg.get('builder') == 'trempealeau':
        img = trempealeau(cfg)
        w = img.width
        cfg = dict(cfg, crop=(0, 0, w, img.height))
        cover = skyline_mask(img, cfg['sky_tol'], cfg['sky_rows'], cfg['smooth'])
        # Pull the edge down past the haze that clings to the stretched crests, then soften the steps the stretch makes.
        cover = cover.filter(ImageFilter.MinFilter(cfg.get('erode', 1) * 2 + 1)).filter(ImageFilter.GaussianBlur(2))
        img.save(os.path.join(OUT, name + '_c.jpg'), quality=88, optimize=True)
        black = Image.new('L', img.size, 0)
        Image.merge('RGB', (cover, black, black)).save(os.path.join(OUT, name + '_m.jpg'), quality=92, subsampling=0)
        print(f'{name}: {img.width}x{img.height} (composite)')
        return
    src = Image.open(os.path.join(SRC, cfg['src'])).convert('RGB')
    img = src.crop(cfg['crop'])
    w = cfg['width']
    h = round(img.height * w / img.width)
    img = img.resize((w, h), Image.LANCZOS)
    if cfg.get('mode') == 'flood':
        cover = flood_sky_mask(img, cfg['flood_lum'], cfg['flood_std'], cfg['flood_br'], cfg.get('erode', 2))
    elif cfg.get('sky', True):
        cover = skyline_mask(img, cfg['sky_tol'], cfg['sky_rows'], cfg['smooth']).filter(ImageFilter.GaussianBlur(.6))
    else:
        cover = Image.new('L', img.size, 255)
    # Animated water (the sky shader flows the photograph there): green the river, blue the falls.
    s = w / (cfg['crop'][2] - cfg['crop'][0])   # output pixels per source pixel
    river = poly_mask(img.size, cfg.get('river', []), s, cfg['crop'], 4)
    falls = poly_mask(img.size, cfg.get('falls', []), s, cfg['crop'], 3)
    img.save(os.path.join(OUT, name + '_c.jpg'), quality=88, optimize=True)
    Image.merge('RGB', (cover, river, falls)).save(os.path.join(OUT, name + '_m.jpg'), quality=92, subsampling=0)
    print(f'{name}: {w}x{h}')


def repair_lighthouse_mask():
    """Restore solid alpha coverage over Split Rock Lighthouse's lantern parapet and finial stem (Item 2.2)."""
    from PIL import ImageDraw
    p = os.path.join(OUT, 'lighthouse_wp1_m.jpg')
    arr = np.asarray(Image.open(p).convert('RGB')).copy()
    r = arr[..., 0]
    patch = Image.new('L', (r.shape[1], r.shape[0]), 0)
    d = ImageDraw.Draw(patch)
    d.polygon([(301, 74), (309, 74), (313, 89), (296, 89)], fill=255)
    d.polygon([(280, 120), (334, 120), (341, 134), (344, 148), (266, 148), (273, 134)], fill=255)
    arr[..., 0] = np.maximum(r, np.asarray(patch.filter(ImageFilter.GaussianBlur(1.0))))
    arr[..., 1] = 0; arr[..., 2] = 0
    Image.fromarray(arr, 'RGB').save(p, quality=92, subsampling=0)
    print('lighthouse_wp1: repaired lantern parapet & finial mask')


if __name__ == '__main__':
    names = sys.argv[1:] or list(BACKDROPS)
    for n in names:
        if n == 'repair_lighthouse':
            repair_lighthouse_mask()
        else:
            make(n, BACKDROPS[n])
