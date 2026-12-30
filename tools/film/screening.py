"""Make a local QuickTime copy with optional English captions from the approved game movie."""
import hashlib
from pathlib import Path
import re
import subprocess
import tempfile

from encode import check, height, load, output, require, seconds, streams, timeline, work


def run(*args):
    return subprocess.check_output(['ffmpeg', '-nostdin', '-v', 'error', '-xerror', *args])


def cues(text):
    def full(time):
        return time if time.count(':') == 2 else '00:' + time

    result = []
    for block in text.strip().replace('\r', '').split('\n\n'):
        if '-->' not in block:
            continue
        when, *lines = block.splitlines()
        start, end = re.split(r'\s+-->\s+', when)
        result.append((full(start), full(end), ' '.join(lines)))
    return result


def packets(path):
    return run('-i', path, '-map', '0:v:0', '-map', '0:a:0', '-c', 'copy',
               '-f', 'streamhash', '-hash', 'sha256', '-')


def remux(source, captions, target, frames, title="Bath Time’s Over"):
    run('-i', source, '-i', captions, '-map', '0:v:0', '-map', '0:a:0', '-map', '1:s:0',
        '-c', 'copy', '-c:s', 'mov_text', '-metadata:s:s:0', 'language=eng',
        '-metadata:s:s:0', 'handler_name=English captions', '-disposition:s:0', 'default',
        '-metadata', 'title=' + title, '-movflags', '+faststart', target)
    tracks = streams(target)
    require([t['codec_name'] for t in tracks] == ['h264', 'aac', 'mov_text'], 'Unexpected tracks')
    require(int(tracks[0]['nb_frames']) == frames, 'Missing picture')
    require(tracks[2]['tags']['language'] == 'eng', 'Missing English captions')
    require(packets(source) == packets(target), 'Compressed streams differ')
    for original, copied in zip(streams(source), tracks):
        require(all(original[key] == copied[key] for key in ('start_time', 'duration')),
                'Stream timestamps moved')
    restored = run('-i', target, '-map', '0:s:0', '-f', 'webvtt', '-').decode()
    expected = cues(captions.read_text(encoding='utf-8'))
    require(expected and cues(restored) == expected, 'Subtitle timing or text differs')
    print(len(expected), 'timed English cues and matching audio and video streams')


def screen():
    approval = load('data/film-release.json')
    require(approval['reviewed_frames'] == timeline['end'] and
            approval['sha256'] == hashlib.sha256(output.read_bytes()).hexdigest(),
            'Only the approved movie can be screened')
    check(output, seconds)
    work.mkdir(parents=True, exist_ok=True)
    final = work/f"Bath Time's Over — {height}p.mp4"
    require(not final.exists(), 'Keep or move the previous screening copy first')
    with tempfile.TemporaryDirectory(dir=work) as folder:
        movie = Path(folder)/'screening.mp4'
        remux(output, output.with_suffix('.en.vtt'), movie, timeline['end'])
        movie.replace(final)
    print(final)


if __name__ == '__main__':
    screen()
