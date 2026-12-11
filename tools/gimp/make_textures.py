# Winter Postcards 2 - material textures, made in GIMP 3 (run tools\make-textures.ps1).
#
# Scanned layers start from public-domain (CC0 1.0) ambientCG sets fetched by tools\fetch-textures.ps1;
# hand-made layers are generated here from GIMP's noise and blur operations. Every output tiles: local GIMP
# filters run on a 3x3 tiling of the image and the centre is kept, and blurs wrap round.
#
# Outputs (512 x 512, see src/render/textures.hpp), exported by GIMP as JPEG (4:4:4):
#   textures/<name>_a.jpg  rgb albedo (occlusion partly baked in)
#   textures/<name>_s.jpg  r, g normal x, y (OpenGL, +y up the image), b roughness
# The full layers (with height and occlusion) are kept as PNGs in textures/source/_png (not tracked);
# WP_PACK_ONLY=1 re-exports the JPEGs from them.
# The renderer divides each albedo by its own average and multiplies by the set's paint, so an albedo
# carries the material's light and dark detail and local colour shifts, not its overall colour.
import gi, os, math, struct, zlib, random, time, traceback
gi.require_version('Gimp', '3.0'); gi.require_version('Gegl', '0.4')
from gi.repository import Gimp, Gegl, Gio

Gegl.init(None)
ROOT = os.environ.get('WP_ROOT', r'c:\temp\WinterPostcards')
SRC = os.path.join(ROOT, 'textures', 'source')
OUT = os.path.join(ROOT, 'textures')
ONLY = [s for s in os.environ.get('WP_ONLY', '').split(',') if s]
N = 512
FMT = "R'G'B'A u8"
LOG = open(os.path.join(SRC, '_make_textures_%d.log' % os.getpid()), 'w')


def log(*a):
    LOG.write(' '.join(str(x) for x in a) + '\n'); LOG.flush()


# ------------------------------------------------------------------ GIMP helpers
def new_image(w, h):
    img = Gimp.Image.new(w, h, Gimp.ImageBaseType.RGB)
    lay = Gimp.Layer.new(img, 'base', w, h, Gimp.ImageType.RGBA_IMAGE, 100, Gimp.LayerMode.NORMAL)
    img.insert_layer(lay, None, 0)
    return img, lay


def read(lay):
    w, h = lay.get_width(), lay.get_height()
    return bytearray(lay.get_buffer().get(Gegl.Rectangle.new(0, 0, w, h), 1.0, FMT, Gegl.AbyssPolicy.CLAMP))


def write(lay, data):
    w, h = lay.get_width(), lay.get_height()
    buf = lay.get_buffer(); buf.set(Gegl.Rectangle.new(0, 0, w, h), FMT, bytes(data)); buf.flush()
    lay.update(0, 0, w, h)


def load_rgba(path):
    """Loads an image file as RGBA8 bytes (16-bit and grey sources are converted). A non-square source (e.g. a
    2:1 brick sheet) is repeated along its short side to a square, so texels stay square."""
    img = Gimp.file_load(Gimp.RunMode.NONINTERACTIVE, Gio.File.new_for_path(path))
    lay = img.flatten()
    w, h = lay.get_width(), lay.get_height()
    data = bytearray(lay.get_buffer().get(Gegl.Rectangle.new(0, 0, w, h), 1.0, FMT, Gegl.AbyssPolicy.CLAMP))
    img.delete()
    if w != h:
        n = max(w, h)
        rows = [bytes(data[(y % h) * w * 4:((y % h) + 1) * w * 4]) * (n // w) for y in range(n)]
        data, w = bytearray(b''.join(rows)), n
    return data, w


def gimp_filter(lay, op, **props):
    f = Gimp.DrawableFilter.new(lay, op, op)
    cfg = f.get_config()
    for k, v in props.items():
        cfg.set_property(k.replace('_', '-'), v)
    f.update()
    lay.merge_filter(f)


def tile3(data, n):
    rows = [bytes(data[y * n * 4:(y + 1) * n * 4]) * 3 for y in range(n)]
    return bytearray(b''.join(rows) * 3)


def centre(data, n):
    """The middle tile of a 3n x 3n image."""
    w = 3 * n
    return bytearray(b''.join(data[((n + y) * w + n) * 4:((n + y) * w + 2 * n) * 4] for y in range(n)))


def gimp_tiled(data, n, steps, out_n=None):
    """Runs GIMP steps (fn(image, layer)) on a 3x3 tiling, keeps the centre: the result still tiles.
    If out_n is given the tiling is scaled to 3*out_n first (seamless resampling)."""
    img, lay = new_image(3 * n, 3 * n)
    write(lay, tile3(data, n))
    if out_n and out_n != n:
        Gimp.context_set_interpolation(Gimp.InterpolationType.LOHALO)
        img.scale(3 * out_n, 3 * out_n)
        lay = img.get_layers()[0]
        n = out_n
    for s in steps:
        s(img, lay)
    res = centre(read(lay), n)
    img.delete()
    return res


def gimp_plain(data, n, steps):
    img, lay = new_image(n, n)
    write(lay, data)
    for s in steps:
        s(img, lay)
    res = read(lay)
    img.delete()
    return res


def F(op, **props):
    return lambda img, lay: gimp_filter(lay, op, **props)


def blur_loop(sd):
    return F('gegl:gaussian-blur', std_dev_x=float(sd), std_dev_y=float(sd))


def wrapped_blur(data, n, sd):
    """A Gaussian blur that wraps round (GIMP 3 has no 'loop' edge mode): blurred on the 3x3 tiling."""
    return gimp_tiled(data, n, [blur_loop(sd)])


# ------------------------------------------------------------------ pixel helpers (bytes, C-speed slicing)
LIN = [((c / 255) / 12.92 if c / 255 <= .04045 else ((c / 255 + .055) / 1.055) ** 2.4) for c in range(256)]


def to8(x):
    return 0 if x <= 0 else 255 if x >= 1 else int(x * 255 + .5)


def srgb8(lin):
    lin = 0 if lin <= 0 else 1 if lin >= 1 else lin
    return to8(lin * 12.92 if lin <= .0031308 else 1.055 * lin ** (1 / 2.4) - .055)


SRGB = [srgb8(i / 4095) for i in range(4096)]   # linear (12 bit) -> sRGB8


def lin_to8(x):
    return SRGB[0 if x <= 0 else 4095 if x >= 1 else int(x * 4095 + .5)]


def chan(data, c):
    return data[c::4]


def setchan(data, c, vals):
    data[c::4] = bytes(vals)


def grey(data):
    return bytes((r * 54 + g * 183 + b * 19) >> 8 for r, g, b in zip(data[0::4], data[1::4], data[2::4]))


def from_grey(g, a=255):
    out = bytearray(len(g) * 4)
    out[0::4] = g; out[1::4] = g; out[2::4] = g; out[3::4] = bytes([a]) * len(g)
    return out


def levels(g, lo_pct=1, hi_pct=99, gamma=1.0):
    """Stretches a grey channel between two percentiles (auto-levels), with a gamma."""
    hist = [0] * 256
    for v in g:
        hist[v] += 1
    tot, acc, lo, hi = len(g), 0, 0, 255
    for i in range(256):
        acc += hist[i]
        if acc >= tot * lo_pct / 100:
            lo = i; break
    acc = 0
    for i in range(255, -1, -1):
        acc += hist[i]
        if acc >= tot * (100 - hi_pct) / 100:
            hi = i; break
    hi = max(hi, lo + 1)
    lut = bytes(to8(max(0.0, min(1.0, (i - lo) / (hi - lo))) ** gamma) for i in range(256))
    return bytes(g).translate(lut)


def normals_from_height(h, n, strength):
    """Tileable OpenGL normal map (rg) from a height channel by central differences (wrapping)."""
    rows = [h[y * n:(y + 1) * n] for y in range(n)]
    nx = bytearray(n * n); ny = bytearray(n * n)
    k = strength / 255.0
    for y in range(n):
        r, up, dn = rows[y], rows[(y - 1) % n], rows[(y + 1) % n]
        base = y * n
        for x in range(n):
            dx = (r[(x + 1) % n] - r[x - 1]) * k
            dy = (up[x] - dn[x]) * k     # +y is up the image
            il = 1 / math.sqrt(dx * dx + dy * dy + 1)
            nx[base + x] = to8(.5 - .5 * dx * il)
            ny[base + x] = to8(.5 - .5 * dy * il)
    return nx, ny


def cavity_ao(h, n, sd, depth):
    """Ambient occlusion from height: how far a point lies below its blurred surroundings."""
    b = wrapped_blur(from_grey(h), n, sd)
    bh = chan(b, 0)
    return bytes(to8(1 - depth * max(0, bv - hv) / 255) for hv, bv in zip(h, bh))


def write_png(path, n, rgba):
    stride = n * 4
    raw = bytearray()
    for y in range(n):
        row = rgba[y * stride:(y + 1) * stride]
        sub = bytes((row[i] - (row[i - 4] if i >= 4 else 0)) & 255 for i in range(stride))   # PNG 'Sub' filter
        raw += b'\x01' + sub

    def chunk(t, d):
        return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', n, n, 8, 6, 0, 0, 0)) + \
        chunk(b'IDAT', zlib.compress(bytes(raw), 9)) + chunk(b'IEND', b'')
    with open(path, 'wb') as f:
        f.write(png)


def pack(albedo_rgb, ao, nx, ny, height, rough):
    a = bytearray(N * N * 4); s = bytearray(N * N * 4)
    a[0::4] = albedo_rgb[0::4]; a[1::4] = albedo_rgb[1::4]; a[2::4] = albedo_rgb[2::4]; a[3::4] = ao
    s[0::4] = nx; s[1::4] = ny; s[2::4] = height; s[3::4] = rough
    return a, s


def save(name, a, s):
    """Keeps the full layer (albedo + AO, normal + height + roughness) as PNGs in textures/source/_png (not
    shipped), then exports the shipped pair."""
    d = os.path.join(SRC, '_png'); os.makedirs(d, exist_ok=True)
    write_png(os.path.join(d, name + '_a.png'), N, a)
    write_png(os.path.join(d, name + '_s.png'), N, s)
    write_preview(name, a, s)
    export_shipped(name, a, s)
    log('wrote', name)


def export_jpeg(path, rgb3, quality):
    """GIMP's JPEG export at full chroma resolution (4:4:4), so normal-map channels are not smeared."""
    img = Gimp.Image.new(N, N, Gimp.ImageBaseType.RGB)
    lay = Gimp.Layer.new(img, 'l', N, N, Gimp.ImageType.RGB_IMAGE, 100, Gimp.LayerMode.NORMAL)
    img.insert_layer(lay, None, 0)
    buf = lay.get_buffer(); buf.set(Gegl.Rectangle.new(0, 0, N, N), "R'G'B' u8", bytes(rgb3)); buf.flush()
    proc = Gimp.get_pdb().lookup_procedure('file-jpeg-export')
    cfg = proc.create_config()
    cfg.set_property('run-mode', Gimp.RunMode.NONINTERACTIVE)
    cfg.set_property('image', img)
    cfg.set_property('file', Gio.File.new_for_path(path))
    cfg.set_property('quality', quality)
    cfg.set_property('optimize', True)
    cfg.set_property('sub-sampling', 'sub-sampling-1x1')
    for k in ('include-exif', 'include-iptc', 'include-xmp', 'include-color-profile', 'include-thumbnail', 'include-comment'):
        cfg.set_property(k, False)
    proc.run(cfg)
    img.delete()


def export_shipped(name, a, s):
    """textures/<name>_a.jpg: albedo with 60 % of the occlusion baked in; textures/<name>_s.jpg: normal x, y and
    roughness (the layout src/render/textures.hpp expects)."""
    ao = a[3::4]
    alb = bytearray(N * N * 3)
    for c in range(3):
        alb[c::3] = bytes(lin_to8(LIN[v] * (.4 + .6 * o / 255)) for v, o in zip(a[c::4], ao))
    sur = bytearray(N * N * 3)
    sur[0::3] = s[0::4]; sur[1::3] = s[1::4]; sur[2::3] = s[3::4]
    export_jpeg(os.path.join(OUT, name + '_a.jpg'), alb, .9)
    export_jpeg(os.path.join(OUT, name + '_s.jpg'), sur, .93)


def read_png_rgba(path):
    data, w = load_rgba(path)
    return data


def write_preview(name, a, s):
    """textures/source/_preview/<name>.png (not shipped): the albedo tiled 2x2 at half size (seams show as lines),
    then the normal map, the height and the occlusion."""
    h = N // 2
    def half(ch):
        return [ch[(2 * y) * N + 2 * x] for y in range(h) for x in range(h)]
    alb = [half(a[c::4]) for c in range(3)]
    nx, ny, hh, ao = half(s[0::4]), half(s[1::4]), half(s[2::4]), half(a[3::4])
    nz = [to8(.5 + .5 * math.sqrt(max(0, 1 - ((x / 127.5 - 1) ** 2 + (y / 127.5 - 1) ** 2)))) for x, y in zip(nx, ny)]
    W, H = 4 * h, 2 * h
    img = bytearray(W * H * 4)
    for y in range(H):
        for x in range(W):
            o = (y * W + x) * 4
            if x < N:
                i = (y % h) * h + (x % h); img[o:o + 3] = bytes((alb[0][i], alb[1][i], alb[2][i]))
            elif y < h:
                i = y * h + (x - N) % h
                img[o:o + 3] = bytes((nx[i], ny[i], nz[i])) if x < N + h else bytes((hh[i],) * 3)
            else:
                i = (y - h) * h + (x - N) % h
                img[o:o + 3] = bytes((ao[i],) * 3) if x < N + h else bytes((s[3::4][2 * (y - h) * N + 2 * ((x - N) % h)],) * 3)
            img[o + 3] = 255
    d = os.path.join(SRC, '_preview'); os.makedirs(d, exist_ok=True)
    write_png_wh(os.path.join(d, name + '.png'), W, H, img)


def write_png_wh(path, w, h, rgba):
    raw = b''.join(b'\x00' + bytes(rgba[y * w * 4:(y + 1) * w * 4]) for y in range(h))
    def chunk(t, d):
        return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) +
                chunk(b'IDAT', zlib.compress(raw, 6)) + chunk(b'IEND', b''))


# ------------------------------------------------------------------ scanned (CC0) layers
def src_map(asset, kind):
    d = os.path.join(SRC, asset)
    for f in os.listdir(d):
        if f.endswith('_' + kind + '.png') or f.endswith('_' + kind + '.jpg'):
            return os.path.join(d, f)
    return None


def delight(rgb, sd, strength, desat, contrast):
    """Removes the scan's large-scale light and colour drift: divides each channel by a wide wrapped GIMP blur
    (in linear light), keeping the fine detail. Then optionally desaturates and rescales the detail."""
    blur = wrapped_blur(rgb, N, sd)
    out = bytearray(rgb)
    lin = [[LIN[v] for v in rgb[c::4]] for c in range(3)]
    mean = [sum(ch) / len(ch) for ch in lin]
    res = []
    for c in range(3):
        bl = [LIN[v] for v in blur[c::4]]
        m = mean[c]
        res.append([v * (m / max(b, 1e-4)) ** strength for v, b in zip(lin[c], bl)])
    lum_mean = .2126 * mean[0] + .7152 * mean[1] + .0722 * mean[2]
    r, g, b = res
    for c in range(3):
        m = mean[c]
        vals = []
        for i in range(N * N):
            lum = .2126 * r[i] + .7152 * g[i] + .0722 * b[i]
            v = res[c][i] + (lum * m / max(lum_mean, 1e-4) - res[c][i]) * desat   # toward the grey of its brightness
            vals.append(lin_to8(m + (v - m) * contrast))
        out[c::4] = bytes(vals)
    return out


def scanned(name, asset, tile_px=None, sd=40, strength=1.0, desat=0.0, contrast=1.0, smooth=0, oil=0,
            height_gamma=1.0, normal_from_height=0.0, rough_bias=0, ao_depth=1.6, rotate=False):
    t0 = time.time()
    color, w = load_rgba(src_map(asset, 'Color'))
    # Optional crop of a smaller patch (larger features), then a seamless resample to N.
    def prep(data, srcw):
        if rotate:
            data = gimp_plain_n(data, srcw, [lambda img, lay: img.rotate(Gimp.RotationType.DEGREES90)])
        return gimp_tiled(data, srcw, [], out_n=N)
    rgb = prep(color, w)
    if smooth:
        rgb = gimp_tiled(rgb, N, [F('gegl:mean-curvature-blur', iterations=smooth)])
    if oil:
        rgb = gimp_tiled(rgb, N, [F('gegl:oilify', mask_radius=oil, exponent=8)])
    rgb = delight(rgb, sd, strength, desat, contrast)
    disp_path = src_map(asset, 'Displacement')
    h = chan(prep(load_rgba(disp_path)[0], w), 0) if disp_path else grey(rgb)
    h = levels(h, 1, 99, height_gamma)
    if normal_from_height:
        nx, ny = normals_from_height(h, N, normal_from_height)
    else:
        nrm = prep(load_rgba(src_map(asset, 'NormalGL'))[0], w)
        nx, ny = chan(nrm, 0), chan(nrm, 1)
        if rotate:   # a quarter turn of a normal map: (x, y) -> (-y, x)
            nx, ny = bytes(255 - v for v in ny), nx
    rp = src_map(asset, 'Roughness')
    rough = chan(prep(load_rgba(rp)[0], w), 0) if rp else bytes([200]) * (N * N)
    if rough_bias:
        rough = bytes(max(0, min(255, v + rough_bias)) for v in rough)
    ap = src_map(asset, 'AmbientOcclusion')
    ao = chan(prep(load_rgba(ap)[0], w), 0) if ap else cavity_ao(h, N, 6, ao_depth)
    save(name, *pack(rgb, ao, nx, ny, h, rough))
    log('  %s from %s in %.1fs' % (name, asset, time.time() - t0))


def gimp_plain_n(data, n, steps):
    img, lay = new_image(n, n)
    write(lay, data)
    for s in steps:
        s(img, lay)
    lay = img.get_layers()[0]
    res = read(lay)
    img.delete()
    return res


# ------------------------------------------------------------------ hand-made layers (GIMP noise and blurs)
def hurl(seed, pct):
    """Sparse random specks (GIMP 'Hurl' on black): a field that tiles by construction."""
    img, lay = new_image(N, N)
    write(lay, from_grey(bytes(N * N)))
    gimp_filter(lay, 'gegl:noise-hurl', pct_random=float(pct), repeat=1, seed=seed)
    g = grey(read(lay))
    img.delete()
    return g


def solid(seed, size, detail=3, turbulent=False, ysize=None):
    """GIMP 'Solid Noise' (tileable). ysize: a different size along y (smaller = longer features)."""
    img, lay = new_image(N, N)
    gimp_filter(lay, 'gegl:noise-solid', x_size=float(size), y_size=float(ysize if ysize is not None else size), detail=detail,
                tileable=True, turbulent=turbulent, seed=seed, width=N, height=N)
    g = chan(read(lay), 0)
    img.delete()
    return g


def streaks(seed, pct, length, angle, blur=0.0):
    """Specks smeared into strokes by GIMP's linear motion blur (on the 3x3 tiling, so the strokes wrap)."""
    steps = [F('gegl:motion-blur-linear', length=float(length), angle=float(angle))]
    if blur:
        steps.append(F('gegl:gaussian-blur', std_dev_x=float(blur), std_dev_y=float(blur)))
    return chan(gimp_tiled(from_grey(hurl(seed, pct)), N, steps), 0)


def mix_max(*gs):
    return bytes(max(v) for v in zip(*gs))


def mul(a, b, k=1.0):
    return bytes(to8((x / 255) * (1 - k + k * y / 255)) for x, y in zip(a, b))


def ramp(g, stops):
    """Colour ramp: stops [(pos 0..1, (r, g, b) sRGB 0..255), ...] -> rgba bytes."""
    lut = []
    for i in range(256):
        t = i / 255
        for k in range(1, len(stops)):
            if t <= stops[k][0] or k == len(stops) - 1:
                p0, c0 = stops[k - 1]; p1, c1 = stops[k]
                u = 0 if p1 == p0 else max(0, min(1, (t - p0) / (p1 - p0)))
                lut.append(tuple(int(c0[j] + (c1[j] - c0[j]) * u + .5) for j in range(3)))
                break
    out = bytearray(N * N * 4)
    out[0::4] = bytes(lut[v][0] for v in g); out[1::4] = bytes(lut[v][1] for v in g)
    out[2::4] = bytes(lut[v][2] for v in g); out[3::4] = bytes([255]) * (N * N)
    return out


def make_needles():
    """Conifer needles: crossing sprays of short strokes (two motion-blur directions), clumped by solid noise
    into twigs with dark gaps between them."""
    a = streaks(11, 9, 22, 38, .6)
    b = streaks(12, 9, 22, -38, .6)
    c = streaks(13, 4, 34, 90, .5)     # the twigs' axes
    sprays = levels(mix_max(a, b, c), 2, 99.5, .8)
    clumps = levels(solid(14, 5, 4), 3, 97, 1.0)
    h = mul(sprays, clumps, .75)
    h = levels(h, 1, 99.5)
    alb = ramp(h, [(0, (22, 34, 26)), (.35, (52, 78, 50)), (.75, (96, 120, 72)), (1, (150, 160, 96))])
    nx, ny = normals_from_height(h, N, 5)
    ao = cavity_ao(h, N, 4, 2.2)
    rough = bytes(170 - v // 6 for v in h)
    save('needles', *pack(alb, ao, nx, ny, h, rough))


def make_clay():
    """Modelling clay: fingerprint whorls (contour lines of a smooth GIMP solid noise) pressed all over at
    different strengths, tool smudges (motion-blurred specks) and a fine grain."""
    field = solid(21, 4.5, 2)
    patch = levels(solid(22, 3, 2), 1, 99, .6)
    ridge = bytes(to8(.5 + .5 * math.sin(v / 255 * 2 * math.pi * 16)) for v in field)
    prints = bytes(to8(.5 + (r / 255 - .5) * (.25 + .75 * p / 255)) for r, p in zip(ridge, patch))
    smudge = streaks(23, 2, 40, 20, 1.5)
    grain = chan(gimp_tiled(from_grey(hurl(24, 60)), N, [F('gegl:gaussian-blur', std_dev_x=.8, std_dev_y=.8)]), 0)
    h = bytes(to8(p / 255 * .7 + (255 - s) / 255 * .15 + g / 255 * .15) for p, s, g in zip(prints, smudge, grain))
    h = gimp_tiled(from_grey(h), N, [F('gegl:gaussian-blur', std_dev_x=.9, std_dev_y=.9)])
    h = levels(chan(h, 0), 1, 99)
    mott = levels(solid(25, 4, 3), 1, 99)
    alb = ramp(bytes((a * 3 + b) // 4 for a, b in zip(mott, h)), [(0, (150, 140, 132)), (1, (196, 188, 180))])
    nx, ny = normals_from_height(h, N, 1.6)
    ao = cavity_ao(h, N, 3, 1.2)
    rough = bytes(150 + v // 10 for v in h)
    save('clay', *pack(alb, ao, nx, ny, h, rough))


def make_cotton():
    """Cotton wool: a mat of long soft fibres in many directions, gathered into tufts."""
    fibres = [streaks(31 + k, 1.2, 46, ang, .7) for k, ang in enumerate((0, 33, 71, 104, 142, 167))]
    mat = levels(mix_max(*fibres), 1, 99.6, .7)
    tufts = levels(solid(38, 3, 3), 2, 98, .9)
    h = bytes(to8(m / 255 * .55 + t / 255 * .45) for m, t in zip(mat, tufts))
    h = levels(h, 1, 99.5)
    alb = ramp(h, [(0, (176, 182, 196)), (.5, (226, 228, 234)), (1, (250, 250, 252))])
    nx, ny = normals_from_height(h, N, 3)
    ao = cavity_ao(h, N, 5, 1.6)
    rough = bytes([235]) * (N * N)
    save('cotton', *pack(alb, ao, nx, ny, h, rough))


def stroke_paths(strokes, seed_fill=0):
    """Strokes cubic bezier paths in white on black with GIMP's line stroke (antialiased). Each stroke is
    (x0, y0, x1, y1, x2, y2, x3, y3, width, opacity%). A stroke crossing an edge is drawn again shifted by
    +-N, so the result tiles. Returns the grey channel."""
    img, lay = new_image(N, N)
    Gimp.context_push()
    Gimp.context_set_foreground(Gegl.Color.new('black')); lay.edit_fill(Gimp.FillType.FOREGROUND)
    Gimp.context_set_foreground(Gegl.Color.new('white'))
    Gimp.context_set_stroke_method(Gimp.StrokeMethod.LINE); Gimp.context_set_antialias(True)
    Gimp.context_set_line_cap_style(Gimp.CapStyle.ROUND)
    for st in strokes:
        pts, wdt, opa = st[:8], st[8], st[9]
        xs, ys = pts[0::2], pts[1::2]
        for dx in (-N, 0, N):
            if (dx < 0 and max(xs) < N) or (dx > 0 and min(xs) > 0):
                continue
            for dy in (-N, 0, N):
                if (dy < 0 and max(ys) < N) or (dy > 0 and min(ys) > 0):
                    continue
                p = Gimp.Path.new(img, 's'); img.insert_path(p, None, 0)
                sid = p.bezier_stroke_new_moveto(pts[0] + dx, pts[1] + dy)
                p.bezier_stroke_cubicto(sid, pts[2] + dx, pts[3] + dy, pts[4] + dx, pts[5] + dy, pts[6] + dx, pts[7] + dy)
                Gimp.context_set_line_width(wdt); Gimp.context_set_opacity(opa)
                lay.edit_stroke_item(p)
                img.remove_path(p)
    Gimp.context_pop()
    g = grey(read(lay))
    img.delete()
    return g


def make_rink():
    """Skated ice: long curved blade scratches (GIMP-stroked bezier arcs of random width and depth), crossing
    at every angle, with short hockey-stop gouges and a faint frost."""
    rnd = random.Random(41)
    strokes = []
    for k in range(190):
        x0, y0 = rnd.uniform(0, N), rnd.uniform(0, N)
        ang = rnd.uniform(0, math.pi); L = rnd.uniform(160, 480); bend = rnd.uniform(-.22, .22)
        dx, dy = math.cos(ang) * L, math.sin(ang) * L
        nx, ny = -dy * bend, dx * bend
        strokes.append((x0, y0, x0 + dx / 3 + nx, y0 + dy / 3 + ny, x0 + 2 * dx / 3 + nx, y0 + 2 * dy / 3 + ny, x0 + dx, y0 + dy,
                        rnd.choice((.6, .8, .8, 1.0, 1.0, 1.4, 2.2)), rnd.uniform(10, 60)))
    for k in range(14):   # short gouges
        x0, y0 = rnd.uniform(0, N), rnd.uniform(0, N); ang = rnd.uniform(0, math.pi); L = rnd.uniform(15, 45)
        dx, dy = math.cos(ang) * L, math.sin(ang) * L
        strokes.append((x0, y0, x0 + dx / 3, y0 + dy / 3, x0 + 2 * dx / 3, y0 + 2 * dy / 3, x0 + dx, y0 + dy, rnd.uniform(3, 6), rnd.uniform(30, 60)))
    sc = stroke_paths(strokes)
    sc = levels(sc, 0, 99.8, .8)
    frost = levels(solid(49, 6, 4), 1, 99, 1.0)
    h = bytes(255 - to8(s / 255 * .8) for s in sc)            # scratches are grooves
    whiten = bytes(to8(s / 255 * .85 + f / 255 * .15) for s, f in zip(sc, frost))
    alb = ramp(whiten, [(0, (120, 128, 138)), (1, (236, 240, 246))])
    nx, ny = normals_from_height(h, N, 1.6)
    ao = bytes([255]) * (N * N)
    rough = bytes(to8(.06 + .6 * s / 255) for s in sc)
    save('ice_rink', *pack(alb, ao, nx, ny, h, rough))


def make_felt():
    """Felt: the CC0 felt scan with GIMP fuzz on top (short fibres in every direction, softened)."""
    color, w = load_rgba(src_map('Fabric034', 'Color'))
    rgb = gimp_tiled(color, w, [], out_n=N)
    rgb = delight(rgb, 30, 1.0, .6, 1.5)
    fuzz = levels(mix_max(*[streaks(51 + k, 3, 7, a, .4) for k, a in enumerate((0, 60, 120))]), 1, 99.5)
    body = levels(solid(55, 9, 4), 1, 99)
    h = bytes(to8(f / 255 * .5 + b / 255 * .5) for f, b in zip(fuzz, body))
    rgb2 = bytearray(rgb)
    for c in range(3):
        rgb2[c::4] = bytes(to8((v / 255) * (.88 + .24 * hh / 255)) for v, hh in zip(rgb[c::4], h))
    nx, ny = normals_from_height(h, N, 2.5)
    ao = cavity_ao(h, N, 3, 1.0)
    rough = bytes([240]) * (N * N)
    save('felt', *pack(rgb2, ao, nx, ny, h, rough))


def make_water():
    """Running water. Normals: broad swells, chop and fine ripples (three GIMP solid noises). Albedo: foam -
    bubble clusters (GIMP 'Hurl' specks, blurred round) with lacy rims (their high-pass), gathered into drifting
    rafts by a solid noise. The shader advects both along the river's flow."""
    swell = solid(71, 3, 6); chop = solid(72, 7, 4); fine = solid(73, 14, 3)
    h = levels(bytes(to8(a / 255 * .5 + b / 255 * .32 + c / 255 * .18) for a, b, c in zip(swell, chop, fine)), .5, 99.5)
    nx, ny = normals_from_height(h, N, 3.2)
    small = levels(chan(wrapped_blur(from_grey(hurl(74, 3.0)), N, 1.6), 0), 2, 99.5)
    large = levels(chan(wrapped_blur(from_grey(hurl(75, .6)), N, 4.0), 0), 2, 99.5)
    bub = mix_max(small, large)
    soft = chan(wrapped_blur(from_grey(bub), N, 3.0), 0)
    lace = levels(bytes(max(0, b - s) for b, s in zip(bub, soft)), 1, 99.5)
    rafts = levels(solid(76, 2.5, 4), 5, 95)
    foam = levels(bytes(to8(max(b, l) / 255 * (.3 + .7 * r / 255)) for b, l, r in zip(bub, lace, rafts)), .5, 99.8)
    alb = from_grey(foam)
    save('water', *pack(alb, bytes([255]) * (N * N), nx, ny, h, foam))


def make_falls():
    """Falling water: long vertical strands (GIMP solid noise, stretched along y), finer threads, and clumps
    where the curtain breaks into aerated lumps. Albedo = whiteness, normals from the same field."""
    s1 = solid(81, 16, 4, ysize=1.2)
    s2 = solid(82, 40, 3, ysize=2.5)
    s3 = solid(83, 6, 3, ysize=.8)
    clump = solid(84, 8, 4, ysize=4)
    h = bytes(to8((a / 255 * .45 + b / 255 * .3 + c / 255 * .25) * (.55 + .45 * k / 255)) for a, b, c, k in zip(s1, s2, s3, clump))
    h = levels(h, 1, 99.5, 1.2)
    nx, ny = normals_from_height(h, N, 2.6)
    alb = from_grey(h)
    rough = bytes(to8(.2 + .6 * v / 255) for v in h)
    save('falls', *pack(alb, bytes([255]) * (N * N), nx, ny, h, rough))


def make_sheep_wool():
    """Photorealistic crimped sheep fleece: softly warped two-scale wool staples bridged by dense swirling
    crimped wool fibres, gentle warm lanolin crevice shading, and plush tuft normals."""
    wx = solid(91, 3.5, 4, turbulent=True)
    wy = solid(92, 3.5, 4, turbulent=True)
    # Dense swirling curly wool fibres in 8 angles to bridge staple boundaries with soft fuzzy wool strands.
    fibres = [streaks(93 + k, 3.5, 18, ang, .65) for k, ang in enumerate((0, 23, 47, 71, 95, 118, 141, 164))]
    crimp = levels(mix_max(*fibres), 2, 99.0, .82)
    tuft_n = levels(solid(98, 7.5, 5), 3, 97, .95)
    fine_n = solid(99, 20.0, 4)

    def worley_domes(grid, seed, warp_amp):
        rnd = random.Random(seed)
        pts = [[(gx + rnd.uniform(.10, .90), gy + rnd.uniform(.10, .90)) for gx in range(grid)] for gy in range(grid)]
        out = bytearray(N * N)
        inv = grid / float(N)
        for y in range(N):
            for x in range(N):
                i = y * N + x
                fx = (x + (wx[i] / 255.0 - .5) * warp_amp) * inv
                fy = (y + (wy[i] / 255.0 - .5) * warp_amp) * inv
                cx, cy = int(math.floor(fx)), int(math.floor(fy))
                d1, d2 = 9.0, 9.0
                for dy in (-1, 0, 1):
                    row = pts[(cy + dy) % grid]
                    for dx in (-1, 0, 1):
                        px, py = row[(cx + dx) % grid]
                        rx = (cx + dx) + (px - math.floor(px)) - fx
                        ry = (cy + dy) + (py - math.floor(py)) - fy
                        d = rx * rx + ry * ry
                        if d < d1:
                            d2 = d1; d1 = d
                        elif d < d2:
                            d2 = d
                e = math.sqrt(d2) - math.sqrt(d1)
                dome = max(0.0, 1.0 - d1 * 1.15)
                crease = min(1.0, e * 1.9 + .22)
                out[i] = to8(dome * .48 + crease * .52)
        return bytes(out)

    macro = worley_domes(8, 101, 42.0)
    micro = worley_domes(16, 202, 22.0)
    macro_s = chan(wrapped_blur(from_grey(macro), N, 3.0), 0)
    micro_s = chan(wrapped_blur(from_grey(micro), N, 1.4), 0)
    h = bytes(to8(m / 255 * .34 + u / 255 * .18 + t / 255 * .22 + c / 255 * .18 + f / 255 * .08)
              for m, u, t, c, f in zip(macro_s, micro_s, tuft_n, crimp, fine_n))
    h = levels(h, 2, 99.2, .88)
    alb = ramp(h, [(0.0, (176, 166, 148)), (0.35, (212, 204, 188)), (0.72, (238, 232, 220)), (1.0, (252, 249, 242))])
    nx, ny = normals_from_height(h, N, 3.4)
    ao = cavity_ao(h, N, 5, 1.15)
    rough = bytes(to8(.95 - .07 * v / 255) for v in h)
    save('sheep_wool', *pack(alb, ao, nx, ny, h, rough))


def make_limestone_ashlar():
    """Dressed 19th-century cut-limestone ashlar masonry (Trempealeau dolomite / heritage facades):
    8 staggered running-bond courses, subtle per-block colour shifts, crisp recessed lime-mortar joints,
    fine sedimentary bedding grain, and subtle bush-hammered stone texture."""
    fine = solid(121, 14.0, 5)
    bed = solid(122, 4.0, 4, ysize=18.0)
    speck = chan(wrapped_blur(from_grey(hurl(123, 28.0)), N, .65), 0)
    rnd = random.Random(124)
    rows = 8
    row_h = N // rows
    # Per-row block vertical seams (tileable horizontally) and subtle per-block albedo/height offsets.
    row_blocks = []
    for r in range(rows):
        nb = 3 if (r % 3 == 0) else 4
        off = int((r * 73 + rnd.randint(0, 32)) % N)
        widths = []
        rem = N
        for k in range(nb):
            if k == nb - 1:
                widths.append(rem)
            else:
                w = int(N / nb * rnd.uniform(.82, 1.18))
                w = max(64, min(rem - 64 * (nb - 1 - k), w))
                widths.append(w); rem -= w
        edges = [off]
        for w in widths[:-1]:
            edges.append((edges[-1] + w) % N)
        # Correlated warm buff-limestone variation (luminance & subtle warmth shift, never green/pink).
        tints = []
        for _ in range(nb):
            lum = rnd.uniform(.91, 1.07)
            warm = rnd.uniform(-.025, .025)
            tints.append((lum + warm, lum + warm * .4, lum - warm * .7, rnd.uniform(-.04, .04)))
        row_blocks.append((edges, widths, tints))

    h = bytearray(N * N)
    alb = bytearray(N * N * 4)
    rough = bytearray(N * N)
    for y in range(N):
        r = (y // row_h) % rows
        ry = y - r * row_h
        dy_edge = min(ry, row_h - 1 - ry)
        edges, widths, tints = row_blocks[r]
        nb = len(widths)
        for x in range(N):
            # Find which block contains x.
            dx_from_start = (x - edges[0]) % N
            acc = 0; bi = 0; lx = 0; bw = widths[0]
            for k in range(nb):
                if dx_from_start < acc + widths[k]:
                    bi = k; lx = dx_from_start - acc; bw = widths[k]; break
                acc += widths[k]
            dx_edge = min(lx, bw - 1 - lx)
            i = y * N + x
            # Crisp mortar seam (~3 px recessed + 3 px bevel chamfer).
            wob = (fine[i] / 255.0 - .5) * 1.4
            md = min(dy_edge, dx_edge) + wob
            mortar = max(0.0, min(1.0, (md - 1.8) / 3.2))
            tr, tg, tb, th = tints[bi]
            grain = (fine[i] / 255.0 - .5) * .11 + (bed[i] / 255.0 - .5) * .08 + (speck[i] / 255.0 - .5) * .06
            hv = (0.16 + 0.72 * mortar) + (th + grain * .65) * mortar
            h[i] = to8(hv)
            # Warm cream-buff dressed limestone face vs slightly darker cool-grey mortar joint.
            base_r = 216 * tr * (1.0 + grain)
            base_g = 205 * tg * (1.0 + grain)
            base_b = 184 * tb * (1.0 + grain * 1.1)
            mr, mg, mb = 148, 144, 136
            alb[i * 4 + 0] = max(0, min(255, int(mr + (base_r - mr) * mortar)))
            alb[i * 4 + 1] = max(0, min(255, int(mg + (base_g - mg) * mortar)))
            alb[i * 4 + 2] = max(0, min(255, int(mb + (base_b - mb) * mortar)))
            alb[i * 4 + 3] = 255
            rough[i] = to8(.90 - .10 * mortar + (fine[i] / 255.0 - .5) * .08)
    h_b = bytes(h)
    nx, ny = normals_from_height(h_b, N, 2.2)
    ao = cavity_ao(h_b, N, 4, 1.35)
    save('limestone_ashlar', *pack(alb, ao, nx, ny, h_b, bytes(rough)))


def make_rundle_stone():
    """Downtown Banff Rundle Stone coursed alpine quarry masonry: irregular dark charcoal-slate horizontal
    ledger stones with split-face fracture relief, subtle pewter & ochre mineral variation, and recessed mortar."""
    frac = solid(131, 9.0, 5, turbulent=True)
    ledge = solid(132, 4.5, 4, ysize=14.0)
    grain = solid(133, 22.0, 4)
    rnd = random.Random(134)
    # 12 irregular horizontal courses of varied heights summing to N (512).
    raw_h = [rnd.uniform(28, 56) for _ in range(12)]
    scale_h = N / sum(raw_h)
    heights = [max(24, int(round(v * scale_h))) for v in raw_h]
    heights[-1] += N - sum(heights)
    row_y0 = []
    acc = 0
    for rh in heights:
        row_y0.append(acc); acc += rh
    row_blocks = []
    for r, rh in enumerate(heights):
        nb = rnd.randint(3, 6)
        off = rnd.randint(0, N - 1)
        ws = [rnd.uniform(.65, 1.45) for _ in range(nb)]
        sw = N / sum(ws)
        widths = [max(44, int(round(v * sw))) for v in ws]
        widths[-1] += N - sum(widths)
        # Authentic Rundle stone palette: charcoal slate, blue-grey, pewter, occasional warm iron-buff slab.
        palette = [(74, 78, 86), (92, 96, 102), (62, 66, 74), (112, 108, 100), (84, 86, 90), (118, 104, 88)]
        blocks = []
        for _ in range(nb):
            bc = rnd.choice(palette)
            jit = rnd.uniform(.88, 1.12)
            blocks.append((bc[0] * jit, bc[1] * jit, bc[2] * jit, rnd.uniform(.68, .96), rnd.uniform(-1.0, 1.0)))
        row_blocks.append((off, widths, blocks))

    h = bytearray(N * N)
    alb = bytearray(N * N * 4)
    rough = bytearray(N * N)
    for y in range(N):
        # Locate course r
        r = 0
        for k in range(len(heights)):
            if y < row_y0[k] + heights[k]:
                r = k; break
        ry = y - row_y0[r]; rh = heights[r]
        off, widths, blocks = row_blocks[r]
        nb = len(widths)
        for x in range(N):
            i = y * N + x
            wob = (frac[i] / 255.0 - .5) * 4.5
            dy_e = min(ry, rh - 1 - ry) + wob * .55
            dx_from = (x - off) % N
            acc = 0; bi = 0; lx = 0; bw = widths[0]
            for k in range(nb):
                if dx_from < acc + widths[k]:
                    bi = k; lx = dx_from - acc; bw = widths[k]; break
                acc += widths[k]
            dx_e = min(lx, bw - 1 - lx) + wob * .55
            md = min(dy_e, dx_e)
            stone = max(0.0, min(1.0, (md - 2.2) / 4.2))
            br, bg, bb, bh, tilt = blocks[bi]
            # Chiseled split-face relief across each stone block.
            u = (lx / max(1.0, float(bw))) - .5
            chisel = (ledge[i] / 255.0 - .5) * .26 + (frac[i] / 255.0 - .5) * .16 + (grain[i] / 255.0 - .5) * .08 + tilt * u * .10
            hv = .10 + stone * (bh * .72 + chisel * .24)
            h[i] = to8(hv)
            sh = 1.0 + chisel * .48
            mr, mg, mb = 52, 50, 48
            alb[i * 4 + 0] = max(0, min(255, int(mr + (br * sh - mr) * stone)))
            alb[i * 4 + 1] = max(0, min(255, int(mg + (bg * sh - mg) * stone)))
            alb[i * 4 + 2] = max(0, min(255, int(mb + (bb * sh - mb) * stone)))
            alb[i * 4 + 3] = 255
            rough[i] = to8(.88 - .14 * stone + (grain[i] / 255.0 - .5) * .10)
    h_b = bytes(h)
    nx, ny = normals_from_height(h_b, N, 3.6)
    ao = cavity_ao(h_b, N, 5, 1.75)
    save('rundle_stone', *pack(alb, ao, nx, ny, h_b, bytes(rough)))


# ------------------------------------------------------------------ the layer list
SCANS = [
    # name,          asset,              options
    ('rock_strata',  'Rock061',          dict(sd=48, desat=.35, contrast=1.6, smooth=3)),
    ('rock_ledge',   'Rock030',          dict(sd=48, desat=.6, contrast=1.9, smooth=3)),
    ('rock_boulder', 'Rock062',          dict(sd=40, desat=.6, contrast=1.7, smooth=2)),
    ('bark_scaly',   'Bark004',          dict(sd=32, desat=.5, contrast=1.2, smooth=1)),
    ('bark_furrow',  'Bark001',          dict(sd=32, desat=.5, contrast=1.1, smooth=1, normal_from_height=7)),
    ('wood_grain',   'Wood049',          dict(sd=48, desat=.4, contrast=1.3, smooth=1, normal_from_height=1.5)),
    ('wood_paint',   'PaintedWood009C',  dict(sd=48, desat=.8, contrast=1.5, smooth=1)),
    ('snow_fine',    'Snow006',          dict(sd=48, desat=.9, contrast=1.3)),
    ('snow_drift',   'Snow008A',         dict(sd=64, desat=.9, contrast=1.3)),
    ('ice_natural',  'Ice003',           dict(sd=40, desat=.5, contrast=1.0, smooth=2, normal_from_height=2.5)),
    ('cloth',        'Fabric030',        dict(sd=24, desat=.8, contrast=1.6)),
    ('knit',         'Fabric018',        dict(sd=24, desat=.85, contrast=1.2)),
    ('leather',      'Leather030',       dict(sd=32, desat=.8, contrast=1.5, normal_from_height=2.0)),
    ('brick',        'Bricks085',        dict(sd=64, strength=.8, desat=.2, contrast=1.0, smooth=1)),
    ('roof',         'RoofingTiles013A', dict(sd=64, desat=.7, contrast=1.1)),
    ('plaster',      'Plaster001',       dict(sd=48, desat=.8, contrast=1.6)),
    ('asphalt',      'Asphalt031',       dict(sd=48, desat=.8, contrast=1.4)),
    ('sand',         'Ground049A',       dict(sd=40, desat=.5, contrast=1.2, smooth=1)),
    ('dune',         'Ground097',        dict(sd=64, desat=.7, contrast=1.0)),
    ('workshop_floor', 'WoodFloor040',   dict(sd=96, strength=.45, desat=.15, contrast=1.30, normal_from_height=2.8, rough_bias=-35, ao_depth=1.8)),
    ('workshop_wall',  'Plaster003',     dict(sd=64, strength=.65, desat=.65, contrast=1.55, normal_from_height=3.2, ao_depth=1.6)),
    ('bench_wood',     'Planks023A',     dict(sd=96, strength=.45, desat=.15, contrast=1.35, normal_from_height=2.8, rough_bias=-25, ao_depth=1.8)),
]
MADE = [('felt', make_felt), ('needles', make_needles), ('clay', make_clay), ('cotton', make_cotton), ('ice_rink', make_rink),
        ('water', make_water), ('falls', make_falls), ('sheep_wool', make_sheep_wool),
        ('limestone_ashlar', make_limestone_ashlar), ('rundle_stone', make_rundle_stone)]

try:
    t_all = time.time()
    jobs = [(name, (lambda a=asset, o=opt, n=name: scanned(n, a, **o))) for name, asset, opt in SCANS] + MADE
    if os.environ.get('WP_PACK_ONLY'):   # re-export the shipped JPEGs from the kept PNGs
        jobs = [(name, (lambda n=name: export_shipped(n, read_png_rgba(os.path.join(SRC, '_png', n + '_a.png')),
                                                       read_png_rgba(os.path.join(SRC, '_png', n + '_s.png')))))
                for name, _ in jobs]
    part = os.environ.get('WP_PART', '0/1').split('/')
    k, n = int(part[0]), int(part[1])
    for idx, (name, fn) in enumerate(jobs):
        if (ONLY and name not in ONLY) or idx % n != k:
            continue
        t0 = time.time()
        try:
            fn(); log('  %s in %.1fs' % (name, time.time() - t0))
        except Exception:
            log('FAILED', name, traceback.format_exc())
    log('done in %.0fs' % (time.time() - t_all))
except Exception:
    log(traceback.format_exc())
LOG.close()
