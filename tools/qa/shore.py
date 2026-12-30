"""Compare the Satsuma turn using only shot PNGs, JSON, NumPy and Pillow.
--flight prints the shot input. --compare DIR OLD NEW reads bank-{old,new}-{SD,HD}
inside DIR. OLD and NEW are commit hashes or prefixes. Run once per quality.
"""
import argparse
import json
import math
from pathlib import Path
import re

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]


def read(path):
    return json.loads(path.read_text(encoding='utf-8'))


BANK = read(ROOT/'data/measurement.json')['satsuma_bank']
WIDTH, HEIGHT = BANK['sd']
MID = BANK['half_frames']
NAMES = [f'bank{i:02}' for i in range(2*MID + 1)]


def require(valid, message):
    if not valid:
        raise ValueError(message)


def flight():
    script = read(ROOT/'tests/flights/display-low.json')
    steps = script['steps']
    cut = steps.index({'shot': 'choice'})
    run = [s for s in steps[:cut] if 'shot' not in s]
    require(script['fps'] == 60 and run[-1]['hold'] == steps[cut+1]['hold']
            and min(run[-1]['frames'], steps[cut+1]['frames']) >= MID
            and sum(s.get('frames', 1) for s in run) == BANK['tick'] + 1, 'choice turn changed')
    run[-1]['frames'] -= MID
    for i, name in enumerate(NAMES):
        if i:
            run.append({'hold': steps[cut+1]['hold'], 'frames': 1})
        run.append({'shot': name})
    return {**script, 'steps': run}


def projections(states):
    # The shot omits roll. Propagate rigs.hpp's chase response in both
    # directions from the fitted middle frame. No wave or relief correction.
    chase = read(ROOT/'data/play.json')['camera']
    home = next(t['center'] for t in read(ROOT/'data/pois.json')['theaters'] if t['id'] == 'fort-loofah')
    target = [chase['chase_bank']*math.sin(s['game']['bank_rad']) for s in states]
    lag = math.exp(-chase['chase_response']/flight()['fps'])
    roll = target.copy()
    roll[MID] += BANK['roll_offset_rad']
    for i in range(MID+1, len(states)):
        roll[i] = lag*roll[i-1] + (1-lag)*target[i]
    for i in range(MID, 0, -1):
        roll[i-1] = (roll[i] - (1-lag)*target[i])/lag

    # Sea-plane metres (east from Fort Loofah, north from the grid join)
    # to 960x540 pixel centres. The inverse's north row gives the shore line.
    for state, angle in zip(states, roll):
        cam = state['camera']
        x, height, z = np.add(cam['eye'], state['game']['origin'])
        dx, dy, dz = cam['direction']
        yaw = math.atan2(dx, -dz)
        h, s, c = math.sqrt(1-dy*dy), math.sin(yaw), math.cos(yaw)
        f = HEIGHT/2/math.tan(cam['fovY']/2)
        a, b = math.cos(angle), math.sin(angle)
        eye = [[1, 0, -x], [0, 1, BANK['north_m']-home['north_m']+z], [0, 0, 1]]
        lens = [[f*c, -f*s, 0], [f*dy*s, f*dy*c, f*h*height], [h*s, h*c, -dy*height]]
        yield np.array([[a, b, (WIDTH-1)/2], [-b, a, (HEIGHT-1)/2], [0, 0, 1]]) @ lens @ eye


def line(matrix, x):
    a, b, c = np.linalg.inv(matrix)[1]
    return -(a*x+c)/b


def samples(matrix, middle, scale):
    # Follow the same four SD rows for flicker, but measure isolated peaks
    # on the actual presented grid so interpolation cannot blur the dots.
    warp = matrix @ np.linalg.inv(middle)
    radius = BANK['radius_px']*scale
    for left, right in BANK['columns']:
        x = (np.arange(left*scale, right*scale)+.5)/scale-.5
        y = line(middle, x) + ((np.arange(-radius, radius)+.5)/scale)[:, None]
        points = np.stack(np.broadcast_arrays(x, y, 1)).reshape(3, -1)
        u, v, w = warp @ points
        u, v = ((p/w+.5)*scale-.5 for p in (u, v))
        lo, hi = np.rint(u.reshape(y.shape)[:, [0, -1]].mean(axis=0)).astype(int)
        col = np.arange(lo, hi+1)
        row = np.rint((line(matrix, (col+.5)/scale-.5)+.5)*scale-.5).astype(int)
        require(0 < u.min() and u.max() < WIDTH*scale-1 and v.min() > radius+1
                and v.max() < (HEIGHT-BANK['near_rows'][1])*scale, 'sample outside image')
        yield u, v, col, row


def measure(rgb, coords, scale):
    def luma(p):
        r, g, b = BANK['luma']
        return r*p[..., 0] + g*p[..., 1] + b*p[..., 2]

    stats, strips = {}, []
    for (u, v, x, y), side, sign in zip(coords, ('dark', 'bright'), (-1, 1)):
        i, j = u.astype(int), v.astype(int)
        a, b = u-i, v-j
        top = (1-a)*luma(rgb[j, i]) + a*luma(rgb[j, i+1])
        bottom = (1-a)*luma(rgb[j+1, i]) + a*luma(rgb[j+1, i+1])
        stats[side+'_track'] = (1-b)*top + b*bottom
        radius = scale*BANK['radius_px']
        rows = y + np.arange(-radius, radius+1)[:, None]
        strip = luma(rgb[rows, x])
        strips.append(strip.ravel())
        peak = np.minimum(*(sign*(strip-luma(rgb[rows+d, x])) for d in (-1, 1)))
        peak = np.maximum(peak, 0).max(axis=0)
        stats[side+'_peak'] = peak.mean()
        stats[side+'_dot_pct'] = 100*np.mean(peak >= BANK['dot_levels'])

    # Wider bank and nearer island below the right-hand span.
    _, _, x, y = coords[-1]

    def patch(name):
        lo, hi = BANK[name+'_rows']
        return rgb[y+np.arange(lo*scale, hi*scale)[:, None], x]

    stats['far_gap'] = strips[0].mean()-strips[1].mean()
    stats['edge_gap'] = luma(patch('land')).mean()-luma(patch('water')).mean()
    stats['edge_strength'] = abs(np.diff(luma(patch('edge')), axis=0)).max(axis=0).mean()
    stats['near'] = patch('near').astype(np.int16).reshape(-1, 3)
    return stats


def check(state, base, frame, sha, size, path):
    game, up = state['game'], state['rendering']['upscale']
    fields = ('ticks', 'mission', 'bank_rad', 'position', 'origin', 'highRoute', 'sun',
              'skySeconds', 'samples', 'tier', 'groundRevision', 'tileRevision', 'resident')
    require(game['commit'] == sha and state['frame'] == frame and game['ticks'] == frame-1
            and game['mission'] == 4 and not game['highRoute'] and game['viewReady']
            and not game['misses'] and not game['guesses'], f'{path} wrong build or flight')
    require(state['camera'] == base['camera'] and state['quality'] == base['quality']
            and all(game[k] == base['game'][k] for k in fields), f'{path} unmatched state')
    require([up[k] for k in ('width', 'height', 'outputWidth', 'outputHeight')] == list(size)*2
            and up['active'] == up['mode'] == 'Off' and not up['heldLastPicture']
            and game['tier'] == {'low': 0, 'medium': 1}[state['quality']]
            and game['samples'] == 1, f'{path} unexpected render settings, expected {size}')


def report(pair):
    print('metric                old      new    lower frames')
    for key in pair[0][0]:
        if key == 'near':
            diff = np.concatenate([abs(a[key]-b[key]) for a, b in zip(*pair)])
            print(f'near RGB MAE {diff.mean():.4f}, max {diff.max()}')
            continue
        old, new = (np.array([row[key] for row in rows]) for rows in pair)
        if key.endswith('_track'):
            # A constant or linear brightness change has zero residual.
            old, new = (abs(np.diff(v, n=2, axis=0)).mean(axis=1)/2 for v in (old, new))
            key = key.replace('_track', '_flicker')
        print(f'{key:16} {old.mean():8.3f} {new.mean():8.3f}    {sum(new < old-1e-7):2}/{len(old)}')


def compare(folder, old, new):
    root = Path(folder)
    base = [read(root/'bank-old-SD'/(name+'.json')) for name in NAMES]
    quality = base[0]['quality']
    require(quality in ('low', 'medium') and all(s['quality'] == quality for s in base), 'check preset')
    matrices = list(projections(base))
    middle = matrices[MID]
    ends = np.array([BANK['columns'][0][0], BANK['columns'][1][1]-1])
    require(np.allclose(line(middle, ends), BANK['end_rows'], atol=.01), 'choice projection changed')
    builds = {}
    for tag, prefix in [('old', old), ('new', new)]:
        sha = read(root/f'bank-{tag}-SD'/'bank00.json')['game']['commit']
        require(re.fullmatch('[0-9a-f]{40}', sha) and len(prefix) >= 7 and sha.startswith(prefix),
                f'{tag} build is {sha}, expected {prefix} (at least seven digits)')
        builds[tag] = sha
    runs = {}
    for mode, scale in [('SD', 1), ('HD', 2)]:
        presented = (WIDTH*scale, HEIGHT*scale)
        rendered = tuple(BANK['low_hd_render']) if scale == 2 and quality == 'low' else presented
        pair = [[], []]
        for i, name in enumerate(NAMES):
            coords = list(samples(matrices[i], middle, scale))
            for rows, (tag, sha) in zip(pair, builds.items()):
                path = root/f'bank-{tag}-{mode}'/name
                check(read(path.with_suffix('.json')), base[i], BANK['tick']+1-MID+i, sha, rendered, path)
                with Image.open(path.with_suffix('.png')) as image:
                    require(image.size == presented and image.mode in ('RGB', 'RGBA'), f'{path} unexpected PNG')
                    rows.append(measure(np.asarray(image)[..., :3], coords, scale))
        runs[f'{mode} rendered {rendered}, presented {presented}'] = pair
    print(quality, *builds.values())
    for label, pair in runs.items():
        print(label)
        report(pair)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    task = parser.add_mutually_exclusive_group(required=True)
    task.add_argument('--flight', action='store_true')
    task.add_argument('--compare', nargs=3, metavar=('DIR', 'OLD', 'NEW'))
    args = parser.parse_args()
    if args.flight:
        print(json.dumps(flight()), end='')
    else:
        compare(*args.compare)
