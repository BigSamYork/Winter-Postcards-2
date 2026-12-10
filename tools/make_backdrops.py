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


def make(name, cfg):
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
