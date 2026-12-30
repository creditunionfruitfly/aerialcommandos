"""Edit the television, room and character reels against the locked Keys cameras."""
from __future__ import annotations

import hashlib
import json
import math
from pathlib import Path
import subprocess
import textwrap

import numpy as np
import scipy.signal as signal
from scipy.ndimage import maximum_filter1d
import soundfile as sf
import yaml

from cut import cut, fade, frame, level, loop, rate, scaled

project = Path('audio/film')
delivery = Path('film/out')
post = Path('builds/film/mix')
sheet = json.loads(Path('data/audio/keys.json').read_text())
words = json.loads(Path('data/strings.json').read_text())
seconds = sheet['seconds']
assert rate == sheet['rate']
levels = sheet['levels']


def samples(name, stereo=False):
    reel, start, end = sheet['takes'][name]
    return cut('keys_'+reel, start, end, stereo)


def segment(x, seconds, seam=None):
    if seam:
        x = loop(x, seam)
    return np.tile(x, (math.ceil(frame(seconds)/len(x)), 1))[:frame(seconds)]


def stereo(x, pan):
    angle = (pan+1)*math.pi/4
    return x * np.array([math.cos(angle), math.sin(angle)]) * math.sqrt(2)


def envelope(x, points):
    times, gains = np.array(points).T
    ramp = np.interp(np.arange(len(x)) / rate, times, gains)
    return x*level(ramp[:, None])


def band(x, lo, hi):
    return signal.sosfilt(signal.butter(2, [lo, hi], fs=rate, btype='bandpass', output='sos'), x, axis=0)


def tube(x, other=False):
    bandpass = sheet['tube_station_two' if other else 'tv_hz']
    voice = band(x, *bandpass)
    return np.tanh(scaled(voice, -16)*sheet['tv_drive'])


def lay(dest, x, t, pan=0., reflections=False):
    def add(y, at):
        i = frame(at)
        dest[i:i+len(y)] += y[:max(0, len(dest)-i)]

    add(stereo(x, pan), t)
    if reflections:
        for delay, db, side in sheet['room']:
            add(stereo(x, side)*level(db), t+delay)


def stem(file, x, keys, edits, **extra):
    """Archive selections for the editor. No asset here is in the initial package."""
    path = project/file
    assert np.max(np.abs(x)) <= .95 and np.isfinite(x).all()
    if path.suffix == '.ogg':
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-nostdin', '-f', 'f32le',
                        '-ar', str(rate), '-ac', str(x.shape[1]), '-i', '-',
                        '-c:a', 'libvorbis', '-q:a', '7', '-map_metadata', '-1', str(path)],
                       input=x.astype('<f4').tobytes(), check=True)
    else:
        sf.write(path, x, rate, subtype='PCM_16')
    names = sorted({'keys_'+sheet['takes'][key][0] for key in keys})
    notes = [yaml.safe_load(Path('audio/takes/'+key+'.wav.prov.yaml').read_text()) for key in names]
    record = dict(source='Original sessions for Meanwhile, in the Florida Keys…',
                  tool='Sound by OpenAI and tools/audio/keys.py', role='sound', author_role='sound',
                  date='2026-12-30', license='generated-sound', prompt='\n'.join(y['prompt'] for y in notes),
                  take=names, ranges={k: sheet['takes'][k][1:] for k in keys},
                  edits=edits, samples=len(x), sha256=hashlib.sha256(path.read_bytes()).hexdigest(), **extra)
    Path(str(path)+'.prov.yaml').write_text(yaml.safe_dump(record, allow_unicode=True, width=116))


def room(mix, archive):
    """The fan carries the last cut alone. Its single tired knock never plays in threes."""
    k = sheet['knocks']
    e = sheet['filters']
    outside = scaled(segment(samples('dock', True), sheet['black_at'], .48), levels['dock'])
    lay(mix, fade(envelope(outside, sheet['outside']), .20, .08), 0)
    air = band(samples('blade', True), e['blade_low'], e['upper'])
    air = scaled(segment(air, k['period']*2, k['loop_fade']), levels['blade'])
    knock = fade(samples('knock'), .013, .105)
    blade = np.zeros_like(air)
    lay(blade, fade(air, .04, .06), 0)
    for i in range(2):
        lay(blade, scaled(knock, levels['knock']), i*k['period']+.06, .14, True)
    fan = np.zeros_like(mix)
    pos = k['start'] - k['period']*4 - .15
    while pos<seconds:
        lay(fan, blade, pos)
        pos += k['period']*2
    # The long pause before the carton gives one bare-metal clunk a close-up.
    lay(fan, scaled(knock, levels['bright']), k['bright']-.09, .14, True)
    mix += fade(envelope(fan, sheet['inside']), .1, .22)
    glass = scaled(loop(samples('glass'), .25), levels['tube'])
    lay(mix, fade(segment(glass, sheet['black_at']-5), .06, .22), 5, -.33)
    if archive:
        stem('amb_keys_swamp.ogg', outside, ['dock'], 'Frogs at the dock. Stereo with overlapped edges.')
        stem('loop_keys_fan.ogg', blade, ['blade', 'knock'], 'Two rotations at 40 rpm, one knock a turn.', loop=True)
        stem('loop_keys_tube.ogg', glass, ['glass'], 'A quarter second equal-power join.', loop=True)


def broadcast(mix, archive):
    music, snow = sheet['music'], sheet['static']
    motif = fade(scaled(tube(samples('music', True)), music['gain']), .005, .085)
    lay(mix, envelope(motif, sheet['duck_music']), music['start'], music['pan'], True)
    for key, line, at, db, pan in sheet['voices']:
        entry = words[line]
        dry = samples(key)
        assert frame(entry['duration_s']) == len(dry)
        voice = fade(scaled(tube(dry, key == 'channel_two'), db), .014, .08)
        lay(mix, voice, at, pan, True)
        if archive:
            stem(Path(entry['file']).name+'.ogg', voice, [key], 'Mono through the television cabinet.',
                 caption_id=line, character=entry['speaker'])
    s = band(samples('snow'), sheet['filters']['snow_low'], sheet['tv_hz'][1])
    noise = fade(scaled(segment(s, snow['duration'], .054), snow['db']), .016, .06)
    lay(mix, noise, snow['start'], snow['pan'], True)
    if archive:
        stem('mus_keys_news.ogg', motif, ['music'], 'Four-second instrumental broadcast sting, heard from the screen.',
             tempo_bpm=music['tempo'], first_beat_s=music['first_beat'])
        stem('fx_keys_static_01.wav', noise, ['snow'], 'Channel change, rounded attack and decay.')


def foley(mix, archive):
    carton = np.zeros((frame(6), 2))
    folds = ['fold1', 'fold2', 'fold3', 'sip', 'glug']
    for name, at, gain, pan in sheet['fx']:
        raw = samples(name)
        if name == 'breath':
            raw = band(raw, sheet['filters']['breath_low'], sheet['filters']['upper'])
        x = fade(scaled(raw, gain), .005, .050)
        lay(mix, x, at, pan, True)
        if name in folds:
            lay(carton, x, at-22, pan)
        elif archive:
            output = {'button':'fx_keys_channel_01.wav', 'seat':'fx_keys_chair_01.wav',
                      'breath':'vo_viewer_keys_01.ogg'}[name]
            stem(output, x, [name], 'Synchronous foley. Room reflections added in the final mix.')
    if archive:
        stem('fx_keys_carton_01.wav', carton.mean(1, keepdims=True), folds,
             'Suction, three timed folds and the last drop. The folds follow the carton deformation.')


def captions():
    def stamp(at):
        sec, ms = divmod(round(at*1000), 1000)
        return f'00:{sec//60:02}:{sec%60:02}.{ms:03}'

    cues = ['WEBVTT', '']
    spoken = {}
    previous = 0
    for start, end, text, *span in sheet['captions']:
        assert previous <= start < end <= seconds
        previous = end
        if text in words:
            entry = words[text]
            phrase = entry['caption'].split()
            if span:
                phrase = phrase[span[0]:span[1] if len(span)>1 else None]
            spoken.setdefault(text, []).extend(phrase)
            text = entry['speaker']+': '+' '.join(phrase)
        cues.extend([stamp(start)+' --> '+stamp(end), textwrap.fill(text, 42, break_on_hyphens=False), ''])
    for _, line, *_ in sheet['voices']:
        assert ' '.join(spoken[line]) == words[line]['caption']
    return '\n'.join(cues)


def master(archive=False):
    post.mkdir(parents=True, exist_ok=True)
    project.mkdir(parents=True, exist_ok=True)
    mix = np.zeros((frame(seconds), 2))
    room(mix, archive)
    broadcast(mix, archive)
    foley(mix, archive)
    # A single sample of chair spring can be louder than a whole line.
    # Hold the stereo pair together across just those short transients.
    limit = sheet['lookahead']
    peak = maximum_filter1d(np.abs(mix).max(axis=1), frame(limit['hold_s']))
    gain = np.minimum(1., level(limit['knee_db'])/np.maximum(peak, 1.e-12))
    window = np.hanning(frame(limit['smooth_s']))
    smoothed = signal.fftconvolve(1-gain, window/window.sum(), mode='same')
    mix *= 1 - smoothed[:, None]
    export = post/'meanwhile-in-the-keys.wav'
    # Measure the complete edit, then make a single fixed gain change. This
    # preserves both the newsreader's attack and the quiet fan under black.
    analysis = subprocess.run(['ffmpeg','-v','info','-nostdin','-f','f32le','-ar',str(rate),
                               '-ac','2','-i','-', '-af','loudnorm=print_format=json',
                               '-f','null','-'], input=mix.astype('<f4').tobytes(), check=True,
                              capture_output=True).stderr.decode()
    measured = json.loads(analysis[analysis.rfind('{'):analysis.rfind('}')+1])
    gain = min(sheet['target_lufs']-float(measured['input_i']),
               sheet['ceiling_dbtp']-float(measured['input_tp']))
    sf.write(export, mix*level(gain), rate, subtype='PCM_24')
    vtt = delivery/'meanwhile-in-the-keys.en.vtt'
    vtt.write_text(captions(), encoding='utf-8')
    print(export, 'gain', round(gain, 2), 'LUFS', round(float(measured['input_i'])+gain, 2),
          'dBTP', round(float(measured['input_tp'])+gain, 2))
    print(hashlib.sha256(export.read_bytes()).hexdigest())


if __name__ == '__main__':
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--archive', action='store_true', help='Also rebuild the editorial sound stems')
    master(parser.parse_args().archive)
