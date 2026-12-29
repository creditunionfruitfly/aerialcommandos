"""Check consecutive frames from tools/mac/rig.mjs for small one-frame flashes.

A pixel must be lighter or darker than *both* adjacent frames, allowing a
small margin for ordinary motion. Match the surrounding patch to distinguish
a fast moving part from a missing triangle. Always inspect flagged frames.
"""
import json
from pathlib import Path
import sys

import cv2
import numpy as np


limits = json.loads(Path('data/art/continuity.json').read_text())
cv2.setNumThreads(1)


def patch_motion(a, b, rect, scale, margin):
    """Fit rigid motion only. A changing surface must not morph into another shape."""
    x, y, w, h = rect
    surround = round(limits['context_pixels'] * scale)
    radius = round(limits['search_pixels'] * scale)
    height, width = b.shape
    x0, y0 = max(0, x-surround), max(0, y-surround)
    x1, y1 = min(width, x+w+surround), min(height, y+h+surround)
    left, top = max(0, x0-radius), max(0, y0-radius)
    template = b[y0:y1, x0:x1]
    search = a[top:y1+radius, left:x1+radius]
    if template.std() < 1:
        return None
    result = cv2.matchTemplate(search, template, cv2.TM_CCOEFF_NORMED)
    _, score, _, (u, v) = cv2.minMaxLoc(result)
    dx, dy = u+left-x0, v+top-y0
    if max(abs(dx), abs(dy)) <= margin:
        return None
    crop = a[y0+dy:y1+dy, x0+dx:x1+dx]
    transform = np.eye(2, 3, dtype=np.float32)
    criteria = (cv2.TERM_CRITERIA_EPS | cv2.TERM_CRITERIA_COUNT,
                limits['fit_iterations'], limits['fit_epsilon'])
    try:
        score, transform = cv2.findTransformECC(template, crop, transform,
                                               cv2.MOTION_EUCLIDEAN, criteria)
    except cv2.error:
        return None
    if score < limits['correlation']:
        return None
    aligned = cv2.warpAffine(crop, transform, (x1-x0, y1-y0),
                             flags=cv2.INTER_LINEAR | cv2.WARP_INVERSE_MAP,
                             borderMode=cv2.BORDER_REPLICATE)
    return aligned[y-y0:y-y0+h, x-x0:x-x0+w]


def extrema(a, b, c, kernel):
    low = cv2.erode(cv2.min(a, c), kernel)
    high = cv2.dilate(cv2.max(a, c), kernel)
    difference = cv2.max(cv2.subtract(low, b), cv2.subtract(b, high))
    return (difference > limits['contrast']).astype(np.uint8)


def isolate(a, b, c, scale, window=None):
    margin = max(1, round(scale*limits['motion_pixels']))
    kernel = np.ones((2*margin+1,)*2, np.uint8)
    outlier = extrema(a, b, c, kernel)
    if window:
        left, top, right, bottom = window
        outlier[:top] = outlier[bottom:] = 0
        outlier[:, :left] = outlier[:, right:] = 0
    _, labels, stats, _ = cv2.connectedComponentsWithStats(outlier)
    for i, (x, y, w, h, area) in enumerate(stats[1:], 1):
        if area <= limits['largest_patch_px'] * scale**2:
            continue
        # The ROI includes a border of extra pixels to track objects crossing it.
        # Only discount pixels actually accounted for by a neighbouring frame.
        rect = (x, y, w, h)
        box = np.s_[y:y+h, x:x+w]
        before, after = (patch_motion(frame, b, rect, scale, margin) for frame in (a, c))
        if before is None and after is None:
            continue
        remaining = extrema(a[box] if before is None else before, b[box],
                            c[box] if after is None else after, kernel)
        outlier[box][(labels[box] == i) & (remaining == 0)] = 0
    _, _, stats, _ = cv2.connectedComponentsWithStats(outlier)
    if len(stats) == 1:
        return 0, None
    x, y, w, h, area = stats[np.argmax(stats[1:, 4])+1]
    return float(area) / scale**2, tuple(map(int, (x, y, w, h)))


def inspect(folder):
    name = folder.name.split('-')[0]
    bounds = limits['regions'][name]
    frames = sorted(folder.glob('*.png'))
    assert len(frames) >= 3, folder
    a = b = None
    best = 0, None, None
    for i, file in enumerate(frames):
        if i:
            assert int(file.stem) == int(frames[i-1].stem)+1, file
        image = cv2.imread(str(file), cv2.IMREAD_GRAYSCALE)
        assert image is not None and image.min() < image.max(), file
        height, width = image.shape
        scale = height / limits['height']
        l, t, r, d = (round(edge*dim) for edge, dim in zip(bounds, (width, height)*2))
        padding = round((limits['search_pixels']+limits['context_pixels'])*scale)
        left, top = max(0, l-padding), max(0, t-padding)
        sample = image[top:d+padding, left:r+padding].copy()
        if a is not None:
            assert a.shape == b.shape == sample.shape, file
            area, where = isolate(a, b, sample, scale, (l-left, t-top, r-left, d-top))
            if area > best[0]:
                x, y, w, h = where
                best = area, frames[i-1].name, (x+left, y+top, w, h)
        a, b = b, sample
    print(folder, len(frames), 'frames, peak %.1f px' % best[0], best[1], best[2], flush=True)
    return best[0] <= limits['largest_patch_px']


def self_check():
    background = np.full((192, 192), 120, np.uint8)
    for tone in (24, 216):
        current = background.copy()
        cv2.fillConvexPoly(current, np.array([[88, 74], [88, 100], [114, 100]]), tone)
        size, _ = isolate(background, current, background, 1)
        assert size > limits['largest_patch_px']
        for step in (1, 32):
            prev = np.roll(current, -step, axis=1)
            after = np.roll(current, step, axis=1)
            assert isolate(prev, current, after, 1)[0] == 0


if __name__ == '__main__':
    self_check()
    reports = [inspect(directory) for folder in map(Path, sys.argv[1:])
               for directory in sorted(folder.iterdir())
               if directory.is_dir() and directory.name.split('-')[0] in limits['regions']]
    if not reports or not all(reports):
        raise SystemExit('Inspect flagged geometry at the listed source frames.')
