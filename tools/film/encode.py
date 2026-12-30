"""Assemble Bath Time's Over from checked Blender plates, the game logo and the stereo master.

Run in the checkout root after tools/art/cinema/manifest.py --write and
tools/audio/film.py. Use FFmpeg with libzimg, libx264 and AAC. A short
--proof uses the first frames to test the title
and mux. It cannot publish a partial movie to film/out.
"""
from argparse import ArgumentParser
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile


def load(file):
    return json.loads(Path(file).read_bytes())


def require(ok, message):
    if not ok:
        raise ValueError(message)


timeline = load('data/art/opening.json')
screen = load('data/cinema.json')['screen']
recipe = load('data/delivery.json')
rate = timeline['fps']
seconds = screen['seconds']
width, height = timeline['delivery']
work = Path('builds/film')
mix = work/'mix/bath-times-over.wav'
logo = Path('art/ui/command.png')
output = Path('film/out/bath-times-over.mp4')


def verify(plates):
    manifest = load(plates/'manifest.json')
    require(manifest['frameCount'] == timeline['end'] == len(manifest['frames']), 'Incomplete render')
    require(manifest['delivery']['size'] == [width, height], 'Plate size mismatch')
    require(manifest['fps'] == rate, 'Frame rate mismatch')
    require(manifest['shots'] == timeline['markers'], 'Ordered cameras differ from the approved cut')
    require(manifest['render']['engine'] == 'CYCLES' and manifest['render']['denoise'], 'Expected denoised Cycles frames')
    scene = Path('film/bath-times-over.blend')
    require(manifest['sceneSha256'] == hashlib.sha256(scene.read_bytes()).hexdigest(),
            'The camera plates and source scene differ')
    for i, (number, _, expected) in enumerate(manifest['frames'], 1):
        picture = plates/'frames/delivery'/f'{i:05d}.png'
        require(number == i and hashlib.sha256(picture.read_bytes()).hexdigest() == expected,
                f'Incorrect or damaged plate {i}')


def streams(file):
    raw = subprocess.check_output(['ffprobe', '-v', 'error', '-show_streams', '-of', 'json', file])
    return json.loads(raw)['streams']


def check(file, duration):
    video, audio = streams(file)
    require(video['codec_name'] == 'h264' and video['pix_fmt'] == 'yuv420p', 'Wrong picture format')
    require(video['width'] == width and video['height'] == height, 'Picture size drift')
    require(video['avg_frame_rate'] == f'{rate}/1' and int(video['nb_frames']) == rate*duration, 'Missing frames')
    require(video['color_range'] == 'tv' and all(video[key] == 'bt709' for key in
            ('color_space', 'color_transfer', 'color_primaries')), 'Unexpected colour profile')
    require(audio['codec_name'] == 'aac' and audio['channels'] == 2, 'Missing stereo mix')
    require(int(audio['sample_rate']) == recipe['audio_rate'], 'Mix rate changed')
    require(all(abs(float(s['duration'])-duration) < 1/rate for s in (video, audio)), 'Sync error')
    require(file.stat().st_size < recipe['maximum_bytes'], 'Movie exceeds the playtest budget')
    with file.open('rb') as src:
        start = src.read(1024*1024)
    require(start[4:8] == b'ftyp' and 0 < start.find(b'moov') < start.find(b'mdat'), 'No fast start')
    print(f'{video["nb_frames"]} frames, {width} × {height}, {duration} s, {file.stat().st_size:,} bytes')


def encode(plates, proof, threads):
    require(threads > 0, 'The encoder requires a positive thread count')
    require(rate*seconds == timeline['end'], 'Screen and timeline differ')
    require([screen['width'],screen['height']] == [width,height], 'Actor and logo coordinates differ')
    sound, = streams(mix)
    require(sound['channels'] == 2 and int(sound['sample_rate']) == recipe['audio_rate']
            and float(sound['duration']) == seconds, 'Rebuild the 48 kHz stereo master')
    if not proof:
        verify(plates)
    duration = recipe['proof_seconds'] if proof else seconds
    title = screen['title_s'] + duration - seconds
    require(title >= 0, 'Proof shorter than title')
    graph = (
        f"[1:v]scale={screen['title_width']}:-1:flags=lanczos,format=rgba,loop=loop=-1:size=1:start=0,"
        f"setpts=N/({rate}*TB),fade=in:st={title}:d={screen['title_fade_s']}:alpha=1,"
        f"fade=out:st={duration-screen['title_tail_s']}:d={screen['title_tail_s']}:alpha=1[logo];"
        f"[0:v][logo]overlay=(main_w-overlay_w)/2:{screen['title_y']}:format=rgb:shortest=1,"
        # Convert Blender's display values too. Merely tagging the codec can
        # leave the sRGB transfer in the frame headers and a different tag in MP4.
        "format=gbrp,zscale=matrixin=gbr:rangein=full:transferin=iec61966-2-1:primariesin=709:"
        "matrix=709:range=limited:transfer=709:primaries=709:dither=error_diffusion,format=yuv420p[picture]"
    )
    pictures = plates/'frames/delivery/%05d.png'
    source = ['ffmpeg','-nostdin','-nostats','-hide_banner','-loglevel','error','-xerror','-y',
              '-threads',str(threads),'-framerate',str(rate),'-start_number','1','-start_number_range','1','-i',pictures,
              '-framerate',str(rate),'-i',logo,'-i',mix,
              '-filter_complex_threads','1','-filter_complex',graph,'-map','[picture]','-t',str(duration)]
    flags = ['-c:v','libx264','-preset','slow','-threads',str(threads),
             '-profile:v',recipe['profile'],'-level:v',recipe['level'],
             '-b:v',f"{recipe['video_kbps']}k",'-maxrate',f"{recipe['max_kbps']}k",
             '-bufsize',f"{recipe['buffer_kbits']}k",'-g',str(rate*recipe['keyframe_seconds']),
             '-color_primaries','bt709','-color_trc','bt709','-colorspace','bt709','-color_range','tv']
    target = work/'proof.mp4' if proof else output
    target.parent.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=work) as folder:
        temp = Path(folder)
        mp4 = temp/'screen.mp4'
        flags.extend(['-passlogfile',str(temp/'picture')])
        subprocess.run(source+flags+['-pass','1','-an','-f','null',os.devnull],check=True)
        audio = ['-map','2:a:0','-c:a','aac','-b:a',f"{recipe['audio_kbps']}k",'-ar',str(recipe['audio_rate'])]
        subprocess.run(source+flags+['-pass','2']+audio+['-movflags','+faststart',mp4],check=True)
        check(mp4, duration)
        mp4.replace(target)
    print(target)


if __name__ == '__main__':
    args = ArgumentParser(description=__doc__)
    args.add_argument('--plates', type=Path, default=Path('film'))
    args.add_argument('--proof', action='store_true')
    args.add_argument('--check', action='store_true')
    args.add_argument('--threads', type=int, default=2)
    selected = args.parse_args()
    if selected.check:
        check(output, seconds)
    else:
        encode(selected.plates, selected.proof, selected.threads)
