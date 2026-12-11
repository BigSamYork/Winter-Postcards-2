# Cuts real trees out of public-domain / CC0 photographs for the photo-tree cards (src/render/backdrop.hpp,
# M_PHOTO): textures/trees/<name>_c.jpg (colour) and <name>_m.jpg (mask), 512 x 1024, the tree standing on the
# bottom edge, centred. The sky behind each tree is keyed against a smooth sky-colour field estimated from the
# pixels that are surely sky; the edges are decontaminated (the sky's colour removed from part-covered pixels) and
# the colour is bled into the transparent area so mipmaps do not fringe. Sources: textures/trees/SOURCES.md
# (downloaded by tools/fetch-backdrops.ps1 into textures/backdrops/source).
# Usage: python tools/make_trees.py [name ...]
import os
import sys

import numpy as np
from PIL import Image, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'textures', 'backdrops', 'source')
OUT = os.path.join(ROOT, 'textures', 'trees')
W, H = 512, 1024

# name: source, crop (l, t, r, b) in source pixels, sky test, key thresholds (colour distance 0..1), bottom fade
# (fraction of the crop height). sky: 'blue' (bluer than the trees) or 'bright' (overcast: brighter, greyer).
TREES = {
    'spruce_pair': dict(src='tree_gallman.jpg', crop=(40, 150, 1140, 2448), sky='bright', key=(.06, .16), fade=.10),
    'fir_rime_big': dict(src='tree_fir_cold.jpg', crop=(160, 160, 1400, 2300), sky='blue', key=(.08, .18), fade=.12),
    'fir_rime_a': dict(src='tree_fir_cold.jpg', crop=(2600, 940, 3060, 1560), sky='blue', key=(.08, .18), fade=.10),
    'fir_rime_b': dict(src='tree_fir_cold.jpg', crop=(3020, 940, 3420, 1560), sky='blue', key=(.08, .18), fade=.10),
    'fir_rime_c': dict(src='tree_fir_cold.jpg', crop=(3400, 900, 3840, 1500), sky='blue', key=(.08, .18), fade=.10),
    # Session 10 tree cards (CC0 / Yellowstone NPS PD)
    'pine_yosemite_r': dict(src='tree_yosemite.jpg', crop=(3180, 20, 3840, 2500), sky='blue', key=(.08, .18), fade=.10),
    'pine_yosemite_l': dict(src='tree_yosemite.jpg', crop=(0, 0, 860, 2500), sky='blue', key=(.08, .18), fade=.12),
    'spruce_norris_a': dict(src='tree_norris_canyon.jpg', crop=(120, 20, 1200, 2200), sky='norris', key=(.06, .15), fade=.10, flat=.035),
    'spruce_norris_b': dict(src='tree_norris_canyon.jpg', crop=(1220, 220, 2060, 2200), sky='norris', key=(.06, .15), fade=.10, flat=.035),
    'spruce_dark_l': dict(src='tree_two_spruce.jpg', crop=(140, 340, 1660, 2520), sky='dark', key=(.10, .24), fade=.10, flat=.045),
    'spruce_dark_r': dict(src='tree_two_spruce.jpg', crop=(1960, 20, 3800, 2520), sky='dark', key=(.10, .24), fade=.10, flat=.045),
}


def _box(a, r, axis):
    n = a.shape[axis]
    pad = [(0, 0)] * a.ndim
    pad[axis] = (r + 1, r)
    c = np.cumsum(np.pad(a, pad, mode='edge'), axis=axis, dtype=np.float64)
    hi = np.take(c, np.arange(2 * r + 1, 2 * r + 1 + n), axis=axis)
    lo = np.take(c, np.arange(0, n), axis=axis)
    return ((hi - lo) / (2 * r + 1)).astype(np.float32)


def blur(a, r):
    # Three box passes per axis approximate a Gaussian of radius ~r.
    b = max(1, int(round(r * .8)))
    a = a.astype(np.float32)
    for _ in range(3):
        a = _box(_box(a, b, 0), b, 1)
    return a


def cut(cfg):
    img = Image.open(os.path.join(SRC, cfg['src'])).convert('RGB').crop(cfg['crop'])
    # Work at about the output size (keying a 4k image is slow and the card is 512 wide).
    s = min(1.0, max(W / img.width, H / img.height) * 1.5)
    img = img.resize((max(1, round(img.width * s)), max(1, round(img.height * s))), Image.LANCZOS)
    a = np.asarray(img, dtype=np.float32) / 255.0
    h, w, _ = a.shape
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    lum = .2126 * r + .7152 * g + .0722 * b
    chroma = a.max(axis=2) - a.min(axis=2)
    if cfg['sky'] == 'blue':
        seed = (b - (r + g) * .5 > .08) & (b > r + .06)
    elif cfg['sky'] == 'norris':
        # Cool grey-blue winter sky behind heavily snow-draped white conifers (sky is darker & bluer than snow).
        seed = (b > r + .035) & (lum > .38) & (lum < .76) & (chroma < .18)
    elif cfg['sky'] == 'dark':
        # Blue-and-white cloudy sky behind dark green spruces: either sky-blue or bright smooth cloud.
        seed = ((b - (r + g) * .5 > .06) & (b > r + .04)) | ((lum > .46) & (b >= r - .02))
    else:
        seed = (lum > np.percentile(lum, 85) - .04) & (chroma < .08)
    # Only trust sky seeds that are part of a smooth area.
    smooth = np.abs(lum - blur(lum, 3)) < .025
    seed &= smooth
    m = seed.astype(np.float32)
    rad = max(8, w // 12)
    sky = blur(a * m[..., None], rad) / np.maximum(blur(m, rad)[..., None], 1e-4)
    # Where no sky seed is near (deep in the crowns) the field is meaningless, but those pixels are tree anyway.
    d = np.sqrt(((a - sky) ** 2).sum(axis=2))
    k0, k1 = cfg['key']
    # The sky is what can be reached from the top edge through sky-coloured pixels: blue shadows inside a snowy crown
    # are enclosed by snow and stay opaque, where a plain colour key would punch holes in them.
    cand = d < k1
    # The sky is smooth; shadows inside the crowns are textured. The fill grows only through smooth sky-coloured
    # pixels; the edge pixels next to it are keyed softly.
    mu = blur(lum, 2)
    std = np.sqrt(np.maximum(blur(lum * lum, 2) - mu * mu, 0))
    strict = cand & (std < cfg.get('flat', .035))
    region = np.zeros_like(cand)
    region[0] = strict[0]
    for _ in range(4 * (h + w)):
        g = region.copy()
        g[1:] |= region[:-1]; g[:-1] |= region[1:]; g[:, 1:] |= region[:, :-1]; g[:, :-1] |= region[:, 1:]
        g &= strict
        if (g == region).all():
            break
        region = g
    edge = region.copy()
    for _ in range(2):
        e = edge.copy(); e[1:] |= edge[:-1]; e[:-1] |= edge[1:]; e[:, 1:] |= edge[:, :-1]; e[:, :-1] |= edge[:, 1:]; edge = e
    region = edge & cand
    alpha = np.where(region, np.clip((d - k0) / (k1 - k0), 0, 1), 1.0)
    # Ragged sides where the crop's edge cuts a neighbouring tree: the edge wanders like bough tips (a straight
    # vertical edge reads as a cut-out at once).
    cols = np.arange(w, dtype=np.float32)[None, :] / w
    yy = np.arange(h, dtype=np.float32)[:, None] / h
    rag = (.5 + .5 * np.sin(yy * 37 + np.sin(yy * 91) * 2)) * .05 + (.5 + .5 * np.sin(yy * 173 + 1.3)) * .02
    side = cfg.get('side', .03)
    alpha *= np.clip((np.minimum(cols, 1 - cols) - rag * (side / .03)) / side, 0, 1)
    # Keep only the tree itself: the opaque region connected to its tip (the topmost opaque pixel in the middle half),
    # through the crown above its base. Neighbours cut by the crop's edges, or touching only at their feet, go.
    solid = alpha > .3
    base = int(h * (1 - cfg['fade'] * 1.5))
    # Seed: the opaque pixel nearest the middle, 40 % of the way down (inside the main crown).
    sy = int(h * .4)
    row = np.where(solid[sy])[0]
    if row.size == 0:
        return np.clip(a, 0, 1), np.zeros_like(alpha)
    tip_y, tip_x = sy, int(row[np.argmin(np.abs(row - w // 2))])
    keep = np.zeros_like(solid)
    keep[tip_y, tip_x] = True
    grow = solid.copy(); grow[base:] = False
    for _ in range(4 * (h + w)):
        g = keep.copy()
        g[1:] |= keep[:-1]; g[:-1] |= keep[1:]; g[:, 1:] |= keep[:, :-1]; g[:, :-1] |= keep[:, 1:]
        g &= grow
        if (g == keep).all():
            break
        keep = g
    # Below the crown, keep the columns the crown spans at its base (the trunk and the lowest boughs).
    span = keep[max(0, base - 3):base].any(axis=0)
    keep[base:] = solid[base:] & span[None, :]
    for _ in range(3):
        e = keep.copy(); e[1:] |= keep[:-1]; e[:-1] |= keep[1:]; e[:, 1:] |= keep[:, :-1]; e[:, :-1] |= keep[:, 1:]; keep = e
    alpha *= keep
    # Close pin-holes, keep fine twigs: a small median, a 1-pixel erosion (the pale fringe where the sky's colour
    # was not fully removed), then a slight blur.
    al = Image.fromarray((alpha * 255).astype(np.uint8)).filter(ImageFilter.MedianFilter(3)).filter(ImageFilter.MinFilter(3)).filter(ImageFilter.GaussianBlur(.7))
    alpha = np.asarray(al, dtype=np.float32) / 255.0
    # (No bottom fade: the cards are sunk into the ground, which hides the cut at the tree's feet.)
    # Decontaminate: c = a * fg + (1 - a) * sky  ->  fg.
    fg = np.where(alpha[..., None] > .02, (a - (1 - alpha[..., None]) * sky) / np.maximum(alpha[..., None], .02), a)
    fg = np.clip(fg, 0, 1)
    return fg, alpha


def pad(fg, alpha):
    h, w = alpha.shape
    s = min(W / w, H / h)
    nw, nh = max(1, round(w * s)), max(1, round(h * s))
    fgi = Image.fromarray((fg * 255).astype(np.uint8)).resize((nw, nh), Image.LANCZOS)
    ali = Image.fromarray((alpha * 255).astype(np.uint8)).resize((nw, nh), Image.LANCZOS)
    c = np.zeros((H, W, 3), np.float32)
    m = np.zeros((H, W), np.float32)
    x0, y0 = (W - nw) // 2, H - nh
    c[y0:, x0:x0 + nw] = np.asarray(fgi, dtype=np.float32) / 255
    m[y0:, x0:x0 + nw] = np.asarray(ali, dtype=np.float32) / 255
    # Bleed the colour outward into the transparent area.
    filled = c * m[..., None]
    wsum = m.copy()
    for rad in (2, 6, 16, 48):
        num = blur(filled, rad)
        den = blur(wsum, rad)
        fill = num / np.maximum(den[..., None], 1e-4)
        hole = (wsum < .5)[..., None]
        filled = np.where(hole, fill * np.minimum(den[..., None] * 4, 1), filled)
        wsum = np.maximum(wsum, np.minimum(den * 4, 1))
    c = np.where(m[..., None] > .5, c, filled)
    # Guarantee a clean transparent top margin so mipmaps never produce horizontal lines above treetops.
    m[:4, :] = 0
    for row in range(4, 14):
        m[row, :] *= (row - 3) / 11.0
    top = 1 - (np.argmax(m.max(axis=1) > .5) / H)    # how far up the card the tree's tip reaches
    return c, m, top


if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    names = sys.argv[1:] or list(TREES)
    for n in names:
        fg, al = cut(TREES[n])
        c, m, top = pad(fg, al)
        Image.fromarray((c * 255).astype(np.uint8)).save(os.path.join(OUT, n + '_c.jpg'), quality=90)
        Image.fromarray((m * 255).astype(np.uint8)).save(os.path.join(OUT, n + '_m.jpg'), quality=95)
        print(f'{n}: tip at {top:.3f} of the card height, width {np.count_nonzero(m.max(axis=0) > .5) / W:.3f}')
