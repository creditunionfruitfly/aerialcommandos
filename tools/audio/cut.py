"""Build the game mix from unmodified Sound by OpenAI takes, retaining a per-cue edit log."""
from pathlib import Path
import json, hashlib, subprocess
from functools import lru_cache
import numpy as np
import soundfile as sf
import scipy.signal as dsp
import yaml

data = Path('data')
cfg = json.loads((data/'audio/cuts.json').read_text())
rate = cfg['rate']
takes = Path('audio/takes')
out = Path('sounds')


def frame(seconds):
    return int(round(seconds * rate))


def level(db):
    return 10.0 ** (db/20)


def scaled(x, db, peak=cfg['peak_db']):
    target = level(db) / max(1e-7, np.sqrt(np.mean(x*x)))
    return x * min(target, level(peak) / max(1e-7, np.max(np.abs(x))))


def fade(x, start=.005, end=.022):
    y = x.copy()
    a, b = frame(start), frame(end)
    if a:
        y[:a] *= np.linspace(0, 1, a)[:, None]
    if b:
        y[-b:] *= np.linspace(1, 0, b)[:, None]
    return y


@lru_cache(maxsize=3)
def source(name):
    x, hz = sf.read(takes/(name+'.wav'), dtype='float32', always_2d=True)
    assert hz == rate
    return x


def cut(name, a, b, stereo=False):
    if name == 'air':
        assert b <= 51 or a >= 57
    x = source(name)[frame(a):frame(b)].astype(np.float64)
    return x if stereo else x.mean(axis=1, keepdims=True)


def loop(x, overlap):
    n = frame(overlap)
    # Start inside the steady part. Crossfade to the original lead-in at the end,
    # so the final sample and sample zero were adjacent in the source recording.
    w = np.linspace(0, np.pi/2, n)[:, None]
    z = x[n:].copy()
    z[-n:] = x[-n:]*np.cos(w) + x[:n]*np.sin(w)
    return z


def log(file, reels, edits, **metadata):
    prompts = []
    for take in reels:
        record = yaml.safe_load((takes/(take+'.wav.prov.yaml')).read_text())
        prompts.append(record['prompt'])
    note = dict(source='chatgpt-sound-generator', tool='Sound by OpenAI', date='2026-12-29',
                license='generated-sound', role='sound', author_role='sound', take=reels,
                prompt='\n'.join(prompts), edits=edits, sha256=hashlib.sha256(file.read_bytes()).hexdigest(),
                **metadata)
    Path(str(file)+'.prov.yaml').write_text(yaml.safe_dump(note, width=118, allow_unicode=True))


def save(file, x, *args, quality=6, **kwargs):
    file.parent.mkdir(parents=True, exist_ok=True)
    assert np.isfinite(x).all() and .001 < np.max(abs(x)) < .89, file
    if file.suffix == '.ogg':
        subprocess.run(['ffmpeg', '-nostdin', '-y', '-v', 'error', '-f', 'f32le', '-ar', str(rate),
                        '-ac', str(x.shape[1]), '-i', '-', '-c:a', 'libvorbis', '-q:a', str(quality),
                        '-map_metadata', '-1', str(file)], check=True, input=x.astype('<f4').tobytes())
    else:
        sf.write(file, x, rate, subtype='PCM_16')
    log(file, *args, **kwargs)


def fx():
    for name, (take, a, b) in cfg['loops'].items():
        x = cut(take, a, b)
        if name in ('air_rush', 'tangent_burner', 'buffet'):
            x = dsp.sosfilt(dsp.butter(2, 48, btype='high', fs=rate, output='sos'), x, axis=0)
        x = scaled(loop(x, cfg['loop_fade']), cfg['loop_rms_db'])
        save(out/'loops'/('loop_'+name+'.ogg'), x, [take], f'{a} to {b}s, mono, equal-power join, level match', loop=True)
    for name, (take, a, b) in cfg['effects'].items():
        x = cut(take, a, b)
        if name.startswith('vitamins_cheeks'):
            x = dsp.sosfilt(dsp.butter(2, 1900, fs=rate, output='sos'), x, axis=0)
        x = fade(x, .002, .045)
        save(out/'fx'/('fx_'+name+'.wav'), x * (level(cfg['fx_peak_db']) / np.max(abs(x))),
             [take], f'{a} to {b}s, mono, head and tail fades, peak match')


def bottle():
    pattern = json.loads((data/'gags.json').read_text())['vitamin_c']['rattle']['pattern_s']
    for variant, takeset in cfg['rattles'].items():
        for number, times in enumerate(takeset, start=1):
            pieces = []
            for i, length in enumerate(pattern):
                if i % 2:
                    pieces.append(np.zeros((frame(length), 1)))
                    continue
                at = times[i//2]
                n = frame(length)
                x = cut('vitamins', at, at+length)
                if variant == 'half':
                    x[int(n*.52):] *= .26
                    x = dsp.sosfilt(dsp.butter(2, 6500, fs=rate, output='sos'), x, axis=0)
                if variant == 'empty' and i == 4:
                    x = x + .28*np.roll(x, frame(.137), axis=0)
                pieces.append(fade(x, .002, .01))
            x = scaled(np.concatenate(pieces), -18, -4)
            name = f'fx_vitamins_rattle_{variant}_{number:02d}.wav'
            save(out/'fx'/name, x, ['vitamins'], f'Splice at {times} seconds using data/gags.json, {variant} fill',
                 pattern_s=pattern)


def speech():
    record = data/'strings.json'
    lines = json.loads(record.read_text())
    lines['_source'] = 'docs/opening-film.md, docs/sound-bible.md, data/missions/wet-feet.json and docs/canon.md for exact lines. HUD and button labels are design values.'
    for name, speaker, a, b, line in cfg['voice']:
        reel = speaker
        x = cut(reel, a, b)
        speaker = reel.removesuffix("_radio")
        radio = name.startswith('call.') or name == 'm01.takeoff.01' or reel.endswith('_radio')
        filtered = dsp.butter(3, [300,3400] if radio else [72,15300], btype='bandpass', fs=rate, output='sos')
        x = scaled(dsp.sosfilt(filtered, x, axis=0), cfg['speech_rms_db'], -2)
        x = fade(np.tanh(x*1.38))
        takes_used = [reel]
        if radio:
            tick = scaled(cut('pilot', 26.37, 26.49), -32)
            x = np.concatenate([fade(tick), x, fade(tick)*.6])
            takes_used.append('pilot')
        x = scaled(x, cfg['speech_rms_db'])
        filename = 'vo_'+speaker+'_'+name.replace('.', '_')
        file = out/'vo'/(filename+'.ogg')
        edits = f'{a} to {b}s, mono, filtered, gentle saturation, level match'
        save(file, x, takes_used, edits + (', radio ticks' if radio else ''),
             quality=5, character=speaker.title(), caption_id=name)
        lines[name] = {'speaker':'Yuzu' if name in ('film.minutes','m01.brief.03') else speaker.title(),
                       'caption':line, 'file':'vo/'+filename, 'duration_s':round(len(x)/rate, 3)}
    record.write_text(json.dumps(lines, indent=2, ensure_ascii=False)+'\n')


def music():
    # Use bar-aligned phrases from one performance to preserve the harmonic center.
    # Repeat the low brass and string figures on the ramp. Bring the piccolo up on the range.
    bpm = cfg['score_bpm']
    phrase = 4*4*60/bpm
    x = cut('scoreL3', 0, 38, stereo=True)
    for mode, order in dict(calm=[0,0,1,0], fight=[0,1,2,3], finale=[2,3,1,3]).items():
        samples = []
        for i, part in enumerate(order):
            n = frame(phrase*(i+1))-frame(phrase*i)
            start = frame(phrase*part)
            piece = x[start:start+n].copy()
            # A 15ms equal-power tail under the first attack preserves the next downbeat.
            length = frame(.015)
            previous = frame((order[i-1]+1)*phrase)
            w = np.linspace(0, np.pi/2, length)[:,None]
            piece[:length] = np.sin(w)*piece[:length]+np.cos(w)*x[previous:previous+length]
            samples.append(piece)
        y = scaled(np.concatenate(samples), -18)
        assert len(y)==frame(cfg['bars']*4*60/bpm)
        save(out/'music'/('mus_loofah_'+mode+'.ogg'), y, ['scoreL3'],
             f'16 bars. Four-bar phrases {order}, 15ms joins and loudness match.', quality=7,
             tempo_bpm=bpm, first_beat_s=0, loop=True, bars=cfg['bars'])


if __name__=='__main__':
    fx()
    bottle()
    speech()
    music()
