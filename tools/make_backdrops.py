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
                        falls=[[(1838, 902), (2078, 898), (2072, 1100), (2066, 1330), (2105, 1420), (1840, 1425), (1826, 1100)],
                               [(1960, 862), (2140, 858), (2140, 902), (1960, 906)]],
                        river=[[(1880, 1420), (1965, 1428), (1905, 1480), (1892, 1545), (1852, 1632), (1822, 1722), (1762, 1822),
                                (1702, 1932), (1582, 1965), (1518, 1902), (1578, 1802), (1618, 1702), (1638, 1602),
                                (1628, 1522), (1718, 1482), (1828, 1442)]]),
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
    if cfg.get('sky', True):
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


if __name__ == '__main__':
    names = sys.argv[1:] or list(BACKDROPS)
    for n in names:
        make(n, BACKDROPS[n])
