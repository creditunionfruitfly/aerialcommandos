"""Grade and release the finished 24 Hz Keys picture with the locked stereo edit.

Run from the repository root. A candidate and its QuickTime copy stay local
until the exact reviewed movie hash is accepted. Reject any missing plate.
"""
from argparse import ArgumentParser
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from encode import check, load, recipe, require, streams, work
from fragments import verify_index
from screening import cues, remux


film = load('data/art/keys.json')
sound = load('data/audio/keys.json')
settings = recipe['keys']
fps, count = film['fps'], film['end']
duration = sound['seconds']
base = 'meanwhile-in-the-keys'
out = Path('film/out')
subtitles = out / (base + '.en.vtt')
delivery = out / (base + '.mp4')
candidate = work / delivery.name
mix = work / 'mix' / (base + '.wav')
receipt = Path('data/film-release.json')
title = 'Meanwhile, in the Florida Keys…'


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def verify_source(source):
    ledger = source / 'film/keys-manifest.json'
    record = load(ledger)
    require(record['fps'] == fps and record['end'] == count == fps * duration, 'Timeline mismatch')
    require(record['black'] == film['black'] == sound['black_at'] * fps + 1, 'Fan tail missing')
    require(record['delivery'] == film['delivery'] and record['master'] == film['master'], 'Frame size mismatch')
    require(record['camera'] == film['markers'] and record['grade'] == film['render']['view'] and
            record['engine'] == film['render']['engine'], 'Changed camera edit, colour or renderer')
    require(record['columns'] == ['frame', 'negative', 'grade', 'master', 'delivery'], 'Unknown plate ledger')
    require(len(record['frames']) == count, 'Partial picture ledger')
    require(record['samples'] == load(source / 'data/art/keys-print.json')['production']['samples'],
            'Expected the final Cycles sampling settings')
    picture = source / record['paths']['delivery']
    for expected, (n, _, _, _, sha) in enumerate(record['frames'], 1):
        require(n == expected, f'Expected plate {expected}, found {n}')
        require(digest(Path(str(picture) % n)) == sha, f'Wrong plate {n}')
    check_art(source)
    archive = source / record['paths']['master']
    require(archive.stat().st_size == record['masterBytes'] and digest(archive) == record['masterSha256'],
            'Damaged master')
    video, = streams(archive)
    require(video['codec_name'] == 'prores' and '4444' in video['profile'] and
            [video['width'], video['height']] == film['master'] and
            int(video['nb_frames']) == count and video['avg_frame_rate'] == f'{fps}/1', 'Wrong master')
    stem, = streams(mix)
    require(stem['codec_name'] == 'pcm_s24le' and stem['channels'] == 2 and
            int(stem['sample_rate']) == sound['rate'] == recipe['audio_rate'] and
            int(stem['duration_ts']) == duration * sound['rate'], 'Use the locked 24-bit stereo master')
    return picture, ledger


def check_art(source):
    subprocess.run([sys.executable, '-B', 'tools/art/keys/negative.py', '--sources'],
                   cwd=source, check=True)


def scan(movie):
    raw = subprocess.run(['node', 'tools/art/cinema/scan.mjs', '--keys', '--video', movie, '--bt709'],
                         stdout=subprocess.PIPE, check=False)
    if not raw.stdout:
        raise ValueError('No scan output')
    report = json.loads(raw.stdout)
    (work / 'keys-scan.json').write_bytes(raw.stdout)
    require(raw.returncode == 0 and report['frames'] == count and report['ok'], 'Flash or decoder check failed')
    require([s['name'] for s in report['shots']] == list(film['markers']), 'Wrong cut list')
    for s in report['shots']:
        print(s['name'], 'jumps', s['jumps'], 'repeats before black', [x for x in s['held'] if x < film['black']])
    print('Peak cycles in a second', report['general']['maxCycles'], 'red', report['red']['maxCycles'])
    return report


def meter(path):
    result = subprocess.run(['ffmpeg','-nostdin','-hide_banner','-i',path,'-map','0:a:0',
                             '-af','loudnorm=print_format=json','-f','null','-'],
                            check=True,capture_output=True).stderr.decode()
    values = json.loads(result[result.rfind('{'):result.rfind('}')+1])
    average, peak = float(values['input_i']), float(values['input_tp'])
    require(abs(average - sound['target_lufs']) <= settings['lufs_tolerance'] and
            peak <= settings['max_dbtp'], 'Out of range AAC level')
    print(average, 'LUFS,', peak, 'dBTP')
    return dict(lufs=average, true_peak_dbtp=peak)


def validate(movie):
    check(movie, duration)
    video, audio = streams(movie)
    require(all(float(s['start_time']) == 0 for s in (video, audio)), 'Opening alignment error')
    # A valid packet count alone would miss a doubled frame or VFR gap.
    raw = subprocess.check_output(['ffprobe','-v','error','-select_streams','v:0','-show_entries',
                                   'packet=pts_time','-of','json',movie])
    times = sorted(float(packet['pts_time']) for packet in json.loads(raw)['packets'])
    require(len(times) == count and all(abs(t * fps - n) < .001 for n,t in enumerate(times)), 'Irregular cadence')
    stamps = cues(subtitles.read_text(encoding='utf-8'))
    require(len(stamps) == len(sound['captions']) and
            any('Citrus Command' in line for _, _, line in stamps), 'Missing or incorrect captions')
    report = scan(movie)
    return dict(meter(movie), peak_cycles=report['general']['maxCycles'], red_cycles=report['red']['maxCycles'])


def encode_movie(picture, track, draft):
    threads = str(settings['threads'])
    color = ('format=gbrp,zscale=matrixin=gbr:rangein=full:transferin=iec61966-2-1:primariesin=709:'
             'matrix=709:range=limited:transfer=709:primaries=709:dither=error_diffusion,format=yuv420p')
    subprocess.run(['ffmpeg','-nostdin','-hide_banner','-nostats','-xerror','-threads',threads,
                    '-framerate',str(fps),'-start_number','1','-start_number_range','1','-i',picture,
                    '-i',track,'-map','0:v:0','-map','1:a:0','-t',str(duration),'-filter_threads','1','-vf',color,
                    '-c:v','libx264','-preset','slow','-profile:v',recipe['profile'],'-level:v',recipe['level'],
                    '-threads',threads,'-crf',str(settings['quality']),'-maxrate',f"{recipe['max_kbps']}k",
                    '-bufsize',f"{recipe['buffer_kbits']}k",'-g',str(fps*recipe['keyframe_seconds']),
                    '-color_primaries','bt709','-color_trc','bt709','-colorspace','bt709','-color_range','tv',
                    '-c:a','aac','-b:a',str(recipe['audio_kbps'])+'k','-ar',str(sound['rate']),
                    '-metadata','title='+title,'-movflags','+faststart',draft], check=True)


def encode(source):
    picture, ledger = verify_source(source)
    with tempfile.TemporaryDirectory(dir=work) as folder:
        draft = Path(folder) / delivery.name
        encode_movie(picture, mix, draft)
        stats = validate(draft)
        show(draft)
        stats.update(sha256=digest(draft), manifest_sha256=digest(ledger), mix_sha256=digest(mix),
                     captions_sha256=digest(subtitles), reviewed_frames=count)
        draft.replace(candidate)
        (work / 'keys-candidate.json').write_text(json.dumps(stats, indent=2)+'\n')
    print('Candidate for review', candidate, stats['sha256'])


def show(movie):
    with tempfile.TemporaryDirectory(dir=work) as folder:
        target = Path(folder) / (title + '.mp4')
        remux(movie, subtitles, target, count, title)
        target.replace(work / target.name)


def approve(sha):
    stats = load(work / 'keys-candidate.json')
    require(sha == stats['sha256'] == digest(candidate), 'Review this exact cut first')
    require(stats['manifest_sha256'] == digest(Path('film/keys-manifest.json')) and
            stats['mix_sha256'] == digest(mix) and stats['captions_sha256'] == digest(subtitles),
            'Source material changed after review')
    check_art(Path('.'))
    validate(candidate)
    shutil.copyfile(candidate, delivery)
    sidecar = Path(str(delivery) + '.prov.yaml')
    sidecar.write_text(f'''source: "Original Cycles animation from film/meanwhile-in-the-keys.blend, film/tv and film/keys-manifest.json."
tool: "Blender 5.3.1, tools/art/keys, tools/film/keys.py, tools/audio/keys.py and FFmpeg"
date: "{film['date']}"
license: original
role: cinematics
audio: "Original Sound by OpenAI takes in audio/takes and audio/film. See data/audio/keys.json for the edit and individual sidecars for prompts."
manifest_sha256: {stats['manifest_sha256']}
mix_sha256: {stats['mix_sha256']}
sha256: {sha}
''', encoding='utf-8')
    stats['index_sha256'] = verify_index(delivery, stats, duration, True)
    verify_index(delivery, stats, duration)
    approval = load(receipt)
    approval['keys'] = stats
    receipt.write_text(json.dumps(approval, indent=2, ensure_ascii=False)+'\n', encoding='utf-8')


def main():
    args = ArgumentParser(description=__doc__)
    option = args.add_mutually_exclusive_group(required=True)
    option.add_argument('--encode', action='store_true')
    option.add_argument('--check', action='store_true')
    option.add_argument('--accept', metavar='SHA256')
    option.add_argument('--screen', action='store_true')
    args.add_argument('--source', type=Path, default=Path('.'), help='Checkout containing the master and plates')
    flags = args.parse_args()
    work.mkdir(parents=True, exist_ok=True)
    if flags.encode:
        encode(flags.source)
    elif flags.accept:
        approve(flags.accept)
    else:
        stats = load(receipt)['keys']
        require(digest(delivery) == stats['sha256'] and digest(subtitles) == stats['captions_sha256'] and
                digest(Path('film/keys-manifest.json')) == stats['manifest_sha256'] and
                stats['reviewed_frames'] == count,
                'Release differs from reviewed picture or captions')
        verify_index(delivery, stats, duration)
        if flags.check:
            validate(delivery)
        else:
            show(delivery)


if __name__ == '__main__':
    main()
