"""Lay the opening against its locked 24 fps Blender cut. Run at project root."""
from pathlib import Path
import json
import math
import hashlib
import yaml
import subprocess
import numpy as np
import scipy.signal as dsp
import soundfile as sf
from cut import cut, loop, fade, scaled, frame, rate, level

out = Path('builds/film/mix')
out.mkdir(exist_ok=True, parents=True)
delivery = Path('film/out')
delivery.mkdir(exist_ok=True, parents=True)
sheet = json.loads(Path('data/audio/opening.json').read_text())
words = json.loads(Path('data/strings.json').read_text())
bed = np.zeros((frame(sheet['seconds']), 2))
mix = np.zeros_like(bed)


def lay(track, x, at, pan=0):
    offset = frame(at)
    ends = min(len(x), len(track) - offset)
    if ends <= 0:
        return
    angle = (1+pan) * math.pi/4
    gains = np.array([math.cos(angle), math.sin(angle)]) * math.sqrt(2)
    track[offset:offset+ends] += x[:ends] * gains


def read(cue):
    x, hz = sf.read('sounds/'+cue, always_2d=True)
    assert hz == rate
    return x


def echo(x, at, kind):
    for delay, db, pan in sheet[kind]:
        lay(mix, x*level(db), at+delay, pan)


for take, first, end, at, rms, pan in sheet['score']:
    x = scaled(cut(take, first, end, stereo=True), rms)
    lay(bed, fade(x, .004, .025), at, pan)

for take, first, end, at, rms, pan, *span in sheet['beds']:
    x = cut(take, first, end, stereo=True)
    if span and frame(span[0]) > len(x):
        y = loop(x, .26)
        x = np.tile(y, (1 + frame(span[0])//len(y), 1))
    if span:
        x = x[:frame(span[0])]
    x = fade(scaled(x, rms), .12 if span else .018, .37 if span else .04)
    lay(bed, x, at, pan)
    if first == 69:
        echo(x, at, 'plop')

for start, end, db in sheet['dips']:
    lo = frame(start)
    hi = frame(end)
    down, up = frame(.12), frame(.27)
    bed[lo-down:lo] *= np.linspace(1.,level(db),down)[:,None]
    bed[lo:hi] *= level(db)
    bed[hi:hi+up] *= np.linspace(level(db),1.,up)[:,None]
mix += bed
for effect, at, db in sheet['effects']:
    x = scaled(read('fx/fx_'+effect+'.wav'), db)
    lay(mix, x, at)
    echo(x, at, 'echo')
for cue, at, db in sheet['voices']:
    x = read(words[cue]['file']+'.ogg')
    if cue == 'film.towels':
        x = dsp.sosfilt(dsp.butter(3,sheet['pa_band_hz'],btype='bandpass',fs=rate,output='sos'), x, axis=0)
    x = scaled(x, db)
    lay(mix, x, at)
    echo(x, at, 'echo')

path = out/'bath-times-over.wav'
source = out/'pre-master.wav'
sf.write(source, fade(mix, .09, .05), rate, subtype='FLOAT')
args = ['ffmpeg','-v','info','-nostdin','-y','-i',str(source),'-af']
target = f"loudnorm=I={sheet['target_lufs']}:TP={sheet['peak_db']}:LRA=12"
analysis = subprocess.run(args+[target+':print_format=json','-f','null','-'], check=True, capture_output=True, text=True)
meas = json.loads(analysis.stderr[analysis.stderr.rindex('{'):].split('}')[0]+'}')
preset = ':'.join([f"measured_{k}={meas['input_'+k]}" for k in ('i','tp','lra','thresh')])
effect = target+':'+preset+':offset='+meas['target_offset']+':linear=true'
subprocess.run(args+[effect,'-ar', str(rate),'-c:a','pcm_s24le',str(path)],check=True,capture_output=True)
assert abs(sf.info(path).duration-sheet['seconds'])<.001

def stamp(t):
    minutes, ms = divmod(round(t*1000),60000)
    return f"00:{minutes:02d}:{ms//1000:02d}.{ms%1000:03d}"

vtt = ['WEBVTT','']
previous = 0
for start, end, line in sheet['captions']:
    assert previous <= start < end <= sheet['seconds']
    previous = end
    if line in words:
        voice = words[line]
        line = voice['speaker']+': '+voice['caption']
    vtt += [stamp(start)+' --> '+stamp(end),line,'']
(delivery/'bath-times-over.en.vtt').write_text('\n'.join(vtt))
# Keep the authored mix on the same clock if the OS has no H.264 decoder.
fallback = Path('sounds/film/bath_times_over.ogg')
fallback.parent.mkdir(exist_ok=True, parents=True)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-nostdin', '-y', '-i', str(path),
                '-map_metadata', '-1', '-c:a', 'libvorbis', '-q:a', '6', str(fallback)], check=True)
reels = {row[0] for part in ('score', 'beds') for row in sheet[part]}
cues = ['sounds/fx/fx_'+cue+'.wav' for cue, *_ in sheet['effects']]
cues += ['sounds/'+words[cue]['file']+'.ogg' for cue, *_ in sheet['voices']]
for cue in cues:
    reels.update(yaml.safe_load(Path(cue+'.prov.yaml').read_text())['take'])
record = dict(source='Sound by OpenAI takes listed in data/audio/opening.json',
              tool='tools/audio/film.py and FFmpeg libvorbis, quality 6', date='2026-12-29',
              license='generated-sound', role='sound', take=sorted(reels),
              prompt='See the full prompt for each take in audio/takes/<take>.wav.prov.yaml',
              edits='Same master and timing as the AAC delivery. 48 kHz stereo.',
              sha256=hashlib.sha256(fallback.read_bytes()).hexdigest())
Path(str(fallback)+'.prov.yaml').write_text(yaml.safe_dump(record))
print(path, sf.info(path).duration)
