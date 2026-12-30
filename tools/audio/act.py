"""Cut the live first act. Run from the root with python3 -B tools/audio/act.py."""
import json
from pathlib import Path

import numpy as np
import scipy.signal as dsp
import soundfile as sf
import yaml

from cut import cfg, cut, data, fade, frame, loop, out, rate, save, scaled, source

sheet = json.loads((data / 'audio/act.json').read_text())


def theater(name):
    return Path('theaters') / name / 'sounds'


def dialogue(only=None):
    catalog = data / 'strings.json'
    lines = json.loads(catalog.read_text())
    lines['_source'] = lines['_source'].replace('data/missions/wet-feet.json', 'data/missions')
    script = {sheet['call']['id']: sheet['call']}
    places = {}
    for name in sheet['missions']:
        mission = json.loads((data / 'missions' / (name + '.json')).read_text())
        # Short mission calls are written once in the caption catalogue.
        # The theater loads while the briefing plays. Keep the first
        # instruction at Fort Loofah for an immediate checkpoint launch.
        for key in mission.get('outbound', {}).get('radio', {}).values():
            assert key not in script
            script[key] = lines[key]
            if key not in sheet['departure_radio']:
                places[key] = mission['theater']
        for row in [*mission['briefing'], *mission['beats'], mission['finish']]:
            script[row['id']] = row
            # Briefings and the launch call are performed at Fort Loofah.
            if row not in mission['briefing'] and row != mission['beats'][0]:
                places[row['id']] = mission['theater']
    # Honeybell makes two distinct calls with a pause for the pilot to react.
    lead = script['m04.bridge.01']
    places['m04.bridge.02'] = 'tampa-bay'
    first, second = lead['caption'].rsplit('. ', 1)
    lead['caption'] = first + '.'
    script['m04.bridge.02'] = dict(lead, id='m04.bridge.02', caption=second)
    assert script.keys() == sheet['voice'].keys()
    tick = fade(scaled(cut('pilot', 26.37, 26.49), -32))
    for key, (name, *points) in sheet['voice'].items():
        if only is not None and key not in only:
            continue
        line = script[key]
        radio = '.brief.' not in key and key != 'm05.peel.01'
        assert name.split('_')[0] == line['speaker'].lower()
        take = 'act1_' + name
        assert len(points) % 2 == 0 and sorted(points) == points
        assert frame(points[-1]) <= len(source(take))
        x = np.concatenate([fade(cut(take, a, b), .002, .008)
                            for a, b in zip(points[::2], points[1::2])])
        edits = f'Mono cuts at {points} s, bandpass, soft saturation and level match'
        if name in sheet['pilot_ratio']:
            ratio = sheet['pilot_ratio'][name]
            x = dsp.resample_poly(x, *ratio, axis=0)
            edits += f", pilot pitch at {ratio} sample ratio"
        filt = dsp.butter(3, [300, 3400] if radio else [72, 15300],
                          btype='bandpass', fs=rate, output='sos')
        x = dsp.sosfilt(filt, x, axis=0)
        x = fade(np.tanh(scaled(x, cfg['speech_rms_db'], -2) * 1.38))
        reels = [take]
        if radio:
            x = np.concatenate([tick, x, tick * .6])
            reels.append('pilot')
            edits += ', radio contacts'
            assert len(x) < 3 * rate, key
        file = 'vo/vo_' + line['speaker'].lower() + '_' + key.replace('.', '_')
        base = theater(places[key]) if key in places else out
        save(base / (file + '.ogg'), scaled(x, cfg['speech_rms_db']), reels, edits,
             quality=5, character=line['speaker'], caption_id=key)
        lines[key] = dict(speaker=line['speaker'], caption=line['caption'],
                          file=file, duration_s=round(len(x) / rate, 3))
        if key in places:
            lines[key]['theater'] = places[key]
    catalog.write_text(json.dumps(lines, ensure_ascii=False, indent=2) + '\n')


def water():
    for place, (zone, a, b) in sheet['coasts'].items():
        take = 'act1_' + place
        x = loop(cut(take, a, b), cfg['loop_fade'])
        save(theater(zone) / 'loops' / ('loop_' + place + '.ogg'), scaled(x, cfg['loop_rms_db']),
             [take], f'Mono from {a} to {b} s, equal-power join and level match', loop=True)
    zone, a, b = sheet['surface']
    x = fade(cut('act1_surface', a, b), .015, .28)
    save(theater(zone) / 'fx/fx_surface_01.wav', scaled(x, cfg['loop_rms_db']),
         ['act1_surface'], f'{a} to {b} s, mono, fade spray under the bottle, level match')


def bottle():
    """One five-second playback head follows the pilot, including photo freezes."""
    gag = json.loads((data / 'gags.json').read_text())['vitamin_c']['beats']['boss']
    cue = json.loads((data / 'flight/act-one.json').read_text())['boss']
    levels = sheet['bottle']
    track = np.zeros((frame(gag['seconds']), 1))
    reels = set()

    def read(name):
        path = out / 'fx' / f'fx_vitamins_{name}_01.wav'
        reels.update(yaml.safe_load(Path(str(path) + '.prov.yaml').read_text())['take'])
        x, hz = sf.read(path, always_2d=True)
        assert hz == rate
        return x

    def spot(when, wave, gain=1, stop=0):
        i = frame(when)
        end = frame(stop or gag['seconds'])
        piece = wave[:end-i]
        track[i:i+len(piece)] += gain * fade(piece, .001, .024)

    spot(0, read('rattle_full'))
    cap = read('cap')
    for n, (a, b) in enumerate(levels['cap']):
        spot(cue['cap_s'] + levels['click_gap_s'] * n, cap[frame(a):frame(b)])
    spot(cue['pour_s'], read('rush'), stop=cue['cheeks_s'])
    spot(cue['cheeks_s'], read('cheeks'), levels['cheeks_gain'], stop=cue['hush_s'])
    gulp = read('gulp')
    # Use just the contact and low swallow. The purr gets its own clean attack.
    wet = np.concatenate((gulp[frame(levels['gulp_start_s']):frame(.27)],
                          gulp[frame(.51):frame(levels['gulp_tail_s'])]))
    spot(cue['gulp_s'], wet, levels['gulp_gain'], stop=cue['eyes_s'])
    spot(cue['eyes_s'], read('purr'), levels['purr_gain'])
    save(theater('green-banana') / 'fx/fx_whole_bottle_01.wav', track, sorted(reels),
         'Assemble six vitamin effects by data/audio/act.json and the exact boss beats in '
         'data/flight/act-one.json. Four cap contacts, pause before one gulp, purr on eye cue.',
         pattern_file='data/flight/act-one.json', edit_date='2026-12-30')


def score():
    bars = sheet['score_bars']
    join = frame(sheet['join_s'])
    curve = np.linspace(0, np.pi / 2, join)[:, None]
    for piece, track in sheet['score'].items():
        take = 'act1_' + track['take']
        tempo = track['tempo_bpm']
        length = frame(bars * 4 * 60 / tempo)
        for mode, start in zip(('fight', 'calm', 'finale'), track['starts'], strict=True):
            # Carry the spill after bar 16 over the first attack, keeping the
            # downbeat at sample zero on all three versions, even after seeking.
            a = frame(start)
            x = source(take)[a:a + length + join].astype('float64')
            assert x.shape == (length + join, 2)
            x[:join] = np.sin(curve) * x[:join] + np.cos(curve) * x[length:]
            edits = f"{bars} bars at {start} s, {sheet['join_s']} s equal-power join, level match"
            save(theater(track['theater']) / 'music' / f'mus_{piece}_{mode}.ogg', scaled(x[:length], sheet['score_rms_db']),
                 [take], edits, quality=7, loop=True, tempo_bpm=tempo, first_beat_s=0, bars=bars)


if __name__ == '__main__':
    dialogue()
    water()
    bottle()
    score()
    # Measure only the final encoded lines, including the pitch adjustment.
    import briefing  # noqa: F401
