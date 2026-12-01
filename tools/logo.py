# Lifts the pencil emblem off the photo of the drawing and saves it as a transparent image for the plugin:
#
#     python tools/logo.py docs/logo_drawing.jpg assets/logo.png
#
# Every pencil stroke keeps its own darkness (soft hatching stays soft, hard lines stay dark). Removed:
#   - the ruled lines: each one is found and followed across the page by its slight blue tint, then only a
#     thin band along it is repaired from the pixels just above and below (so strokes and crossbars that
#     cross or sit on a line stay whole);
#   - the paper and its uneven lighting and shadows: the pencil is marked, and the paper behind it is rebuilt
#     from the real paper around it.
# The image is white with the pencil in the alpha channel; the plugin paints it in graphite grey (Source/Logo.h).
import sys
import numpy as np
from PIL import Image, ImageFilter

CROP = (880, 560, 2610, 3440)   # the part of the photo with the emblem, in the photo's pixels (3000 x 4000)
OUT_WIDTH = 400

def box(a, r, axis):
    """Mean over 2r+1 samples along one axis (edges repeat)."""
    pad = [(0, 0), (0, 0)]
    pad[axis] = (r + 1, r)
    c = np.cumsum(np.pad(a, pad, mode='edge'), axis=axis, dtype=np.float64)
    hi = np.take(c, np.arange(2 * r + 1, c.shape[axis]), axis=axis)
    lo = np.take(c, np.arange(0, c.shape[axis] - 2 * r - 1), axis=axis)
    return ((hi - lo) / (2 * r + 1)).astype(np.float32)

def blur(a, radius):
    """Close to a Gaussian blur of a float array: three box blurs along each axis."""
    r = max(1, int(round(radius * 0.8)))
    a = a.astype(np.float32)
    for _ in range(3):
        a = box(box(a, r, 0), r, 1)
    return a

rgb = np.asarray(Image.open(sys.argv[1]).convert('RGB').crop(CROP)).astype(np.float32)
lum = rgb.mean(axis=2)
H, W = lum.shape

# ---- 1. ruled lines: where they cross the empty left edge
edge = np.median(lum[:, 0:25], axis=1)
base = np.array([np.median(edge[max(0, i - 20):i + 21]) for i in range(H)])
d = base - edge
starts = [i for i in range(3, H - 3) if d[i] > 12 and d[i] == d[i - 3:i + 4].max()]
starts = [s for k, s in enumerate(starts) if k == 0 or s - starts[k - 1] > 30]

# follow each line to the right by its blue tint (pencil is neutral grey), chunk by chunk
chroma = blur(rgb[:, :, 2] - rgb[:, :, 0], 1.5)
lines = []
for y0 in starts:
    xs, ys, y = [], [], float(y0)
    for x in range(0, W - 40, 40):
        lo, hi = int(y) - 10, int(y) + 11
        if lo < 0 or hi > H: break
        prof = chroma[lo:hi, x:x + 40].mean(axis=1)
        k = int(np.argmax(prof))
        if prof[k] - np.median(prof) > 0.6:           # the line is visible in this chunk
            y = lo + k
            xs.append(x + 20); ys.append(y)
    if len(xs) >= 4:
        lines.append(np.polyfit(xs, ys, 2 if len(xs) >= 8 else 1))   # follows the slight bow the camera adds

# repair a thin band along each line from the pixels just above and below it
fixed = lum.copy()
cols = np.arange(W)
for fit in lines:
    yc = np.round(np.polyval(fit, cols)).astype(int)
    for x in range(W):
        y = yc[x]
        if y - 10 < 0 or y + 10 >= H: continue
        top, bottom = lum[y - 9, x], lum[y + 9, x]
        for k in range(-7, 8):
            t = (k + 9) / 18.0
            fixed[y + k, x] = top + (bottom - top) * t

# ---- 2. the paper: mark the pencil, rebuild the paper behind it from the real paper around it
small = fixed[::4, ::4]
local = blur(small, 2)
grain = blur(np.abs(small - blur(small, 1.5)), 4)    # pencil has texture; shadows and lighting are smooth
pencil = (small < blur(small, 30) - 4.0) & (grain > 4.0)   # darker than its surroundings, and textured: pencil
pencil = blur(pencil.astype(np.float32), 6) > 0.05   # and a margin around it
paperw = (~pencil).astype(np.float32)
num, den = blur(local * paperw, 25), blur(paperw, 25)
num2, den2 = blur(local * paperw, 80), blur(paperw, 80)
paper_small = np.where(den > 0.15, num / np.maximum(den, 1e-6), num2 / np.maximum(den2, 1e-6))
paper = np.asarray(Image.fromarray(paper_small.astype(np.float32), mode='F').resize((W, H), Image.BILINEAR))

dark = np.clip((paper - fixed) / np.maximum(paper, 1.0), 0.0, 1.0)

# ---- 3. darkness -> opacity: paper grain below the threshold vanishes, the darkest strokes are fully opaque
alpha = np.clip((dark - 0.035) / 0.26, 0.0, 1.0) ** 0.85
alpha[:, -12:] = 0                                # the page's torn edge

# smooth haze (shadows, smudges) is cleared: pencil always has texture, even in dense shading, haze has none.
# 'texture' is how much the darkness varies at the scale of single strokes, averaged over a small area.
texture = blur(np.abs(dark - blur(dark, 3)), 10)
alpha *= np.clip((texture - 0.006) / 0.010, 0.0, 1.0)

# faint specks that belong to no stroke are cleared
near = blur(alpha, 10)
alpha = np.where((alpha < 0.25) & (near < 0.06), 0.0, alpha)
alpha = np.where((alpha < 0.6) & (blur(alpha, 24) < 0.03), 0.0, alpha)   # and short, lone marks far from the emblem

full = Image.fromarray((alpha * 255).astype(np.uint8))
def save(path, width):
    h = int(round(H * width / W))
    a8 = full.reduce (max (1, W // (width * 2))).resize((width, h), Image.LANCZOS)   # area-average first, then a clean resize
    white = Image.new('L', a8.size, 255)
    Image.merge('RGBA', (white, white, white, a8)).save(path, optimize=True)
    return h
h = save(sys.argv[2], OUT_WIDTH)
# the copy the window shows: twice its on-screen size (56 x 93), for sharp high-resolution displays
small_path = sys.argv[2].replace('.png', '_small.png')
hs = save(small_path, 112)
print(f"ok: {len(lines)} ruled lines removed, {OUT_WIDTH} x {h}, and {small_path} 112 x {hs}")
