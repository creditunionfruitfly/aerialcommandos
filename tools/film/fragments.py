"""Index the approved progressive film for Media Source playback.

Run from the repository root. --write uses FFmpeg 9.0 stream copy. --check
only needs ffprobe and reconstructs the committed fragments in a temporary
file. No second copy of the movie is packaged.
"""
from argparse import ArgumentParser
from base64 import b64decode, b64encode
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile


MOVIE = Path('film/out/bath-times-over.mp4')
INDEX = MOVIE.with_suffix('.mse.json')
SOURCE = ('Lossless FFmpeg remux index from the approved film/out/bath-times-over.mp4 via '
          'tools/film/fragments.py. Runs in original file order are video (+bytes) or audio (-bytes).')


def require(ok, message):
    if not ok:
        raise ValueError(message)


def probe(path):
    fields = ('packet=stream_index,pts,dts,duration,size,pos,flags,data_hash:'
              'packet_side_data=skip_samples,discard_padding:'
              'stream=codec_name,codec_tag_string,profile,time_base,start_pts,extradata_hash')
    return json.loads(subprocess.check_output([
        'ffprobe', '-v', 'error', '-threads', '1', '-show_entries', fields,
        '-show_data_hash', 'sha256', '-of', 'json', path]))


def map_packets(original, copied, frames):
    """Match in decode order within each stream. Interleaving changes on remux."""
    require(original['streams'] == copied['streams'], 'Codec configuration or time base changed')
    require([s['codec_tag_string'] for s in original['streams']] == ['avc1', 'mp4a']
            and original['streams'][1]['profile'] == 'LC', 'Expected AVC and AAC-LC')
    locations = {}
    for track in (0, 1):
        before, after = ([p for p in info['packets'] if p['stream_index'] == track]
                         for info in (original, copied))
        require(before and len(before) == len(after), 'Packet count changed')
        if track == 0:
            require(len(before) == frames, 'Frame count differs from release approval')
        for i, (old, new) in enumerate(zip(before, after)):
            # Check AAC priming explicitly. FFmpeg's container-specific discard
            # flag can differ on its priming packet even with the same edit.
            require(all(old[k] == new[k] for k in ('pts', 'dts', 'duration', 'size', 'data_hash'))
                    and old.get('side_data_list') == new.get('side_data_list')
                    and ('K' in old['flags']) == ('K' in new['flags']),
                    f'Stream {track} packet {i} changed')
            pos = int(new['pos'])
            length = int(old['size'])
            require(length > 0 and pos not in locations, 'Empty or duplicate packet')
            locations[pos] = (int(old['pos']), -length if track else length, 'K' in old['flags'])
    require(len(locations) == len(original['packets']) == len(copied['packets']), 'Unexpected stream')
    return locations


def boxes(file):
    """Only top-level, explicit 32-bit box sizes occur in this delivery."""
    size = file.seek(0, 2)
    start = 0
    result = []
    while start < size:
        file.seek(start)
        require(size - start >= 8, 'Truncated MP4 box')
        length, kind = struct.unpack('>I4s', file.read(8))
        require(8 <= length <= size - start, 'Invalid MP4 box size')
        result.append((kind, start, start + length))
        start += length
    return result


def media(file):
    layout = boxes(file)
    require([kind for kind, _, _ in layout] == [b'ftyp', b'moov', b'free', b'mdat'],
            'Expected original fast-start MP4')
    return layout[-1][1] + 8, layout[-1][2]


def runs_for(locations, start, end, offset):
    """Read a video-first fragment, then coalesce adjacent original-file runs."""
    samples = []
    while start < end:
        require(start in locations, 'Unmapped fragment byte')
        old, count, sync = locations.pop(start)
        if not samples:
            require(sync and count > 0, 'Fragment must begin with a video keyframe')
        samples.append((old, count))
        start += abs(count)
    require(samples and start == end, 'Incomplete fragment')
    runs = []
    for position, count in sorted(samples):
        require(position == offset, 'Missing or overlapping original packet')
        if runs and (runs[-1] > 0) == (count > 0):
            runs[-1] += count
        else:
            runs.append(count)
        offset += abs(count)
    return runs, offset


def encode(raw):
    return b64encode(raw).decode('ascii')


def describe(movie, remux, locations, digest, seconds, source=SOURCE):
    offset, size = media(movie)
    layout = boxes(remux)
    # A file muxer writes a trailing seek table. The streaming player does
    # not need it, and the reconstructed verification file omits it too.
    if layout and layout[-1][0] == b'mfra':
        layout.pop()
    kinds = [kind for kind, _, _ in layout]
    require(len(kinds) > 2 and kinds[:2] == [b'ftyp', b'moov']
            and kinds[2:] == [b'moof', b'mdat'] * ((len(kinds)-2)//2),
            'Expected initialization followed by movie fragment pairs')
    remux.seek(0)
    init = remux.read(layout[1][2])
    avc = init.index(b'avcC')
    require(init[avc+4] == 1, 'Invalid AVC configuration record')
    codecs = 'avc1.' + init[avc+5:avc+8].hex() + ',mp4a.40.2'
    segments = []
    for moof, mdat in zip(layout[2::2], layout[3::2]):
        payload = mdat[1] + 8
        remux.seek(moof[1])
        header = remux.read(payload - moof[1])
        runs, limit = runs_for(locations, payload, mdat[2], offset)
        segments.append(dict(offset=offset, header=encode(header), runs=runs))
        offset = limit
    require(offset == size and not locations, 'Unclaimed audio or video bytes')
    return dict(_source=source, sha256=digest, size=size, type=f'video/mp4; codecs="{codecs}"',
                duration=seconds, init=encode(init), segments=segments)


def reconstruct(movie, index):
    """Mirror the client's range reads, with only one fragment in memory."""
    cursor, size = media(movie)
    require(index['size'] == size, 'Wrong movie size')
    movie.seek(cursor)
    yield b64decode(index['init'], validate=True)
    for segment in index['segments']:
        require(segment['offset'] == cursor, 'Non-contiguous range')
        video, audio = [], []
        for run in segment['runs']:
            require(type(run) is int and 0 < abs(run) <= size - cursor, 'Invalid run')
            (video if run > 0 else audio).append(movie.read(abs(run)))
            cursor += abs(run)
        require(video and audio, 'Missing fragment stream')
        yield b''.join([b64decode(segment['header'], validate=True), *video, *audio])
    require(cursor == size, 'Missing movie tail')


def provenance(data, digest, path=MOVIE):
    # The release date belongs to the approved movie, independent of rebuild time.
    source = Path(str(path) + '.prov.yaml').read_text(encoding='utf-8').splitlines()
    require('sha256: ' + digest in source, 'Source provenance does not match release')
    date, = [line for line in source if line.startswith('date: ')]
    return f'''source: "Fragment offsets and MP4 headers from the approved {path.as_posix()}."
tool: "tools/film/fragments.py, FFmpeg 9.0 stream copy, ffprobe packet verification"
{date}
license: original
role: engine
movie_sha256: {digest}
sha256: {hashlib.sha256(data).hexdigest()}
'''.encode()


def verify_index(asset, approval, seconds, write=False):
    destination = asset.with_suffix('.mse.json')
    sidecar = Path(str(destination) + '.prov.yaml')
    with tempfile.TemporaryDirectory() as folder, asset.open('rb') as movie:
        sha = hashlib.sha256()
        for block in iter(lambda: movie.read(1024 * 1024), b''):
            sha.update(block)
        digest = sha.hexdigest()
        require(digest == approval['sha256'], 'Fetch the approved MP4 via Git LFS before indexing')
        path = Path(folder)/'fragmented.mp4'
        if write:
            version = subprocess.check_output(['ffmpeg', '-version']).split()
            require(version[2] == b'9.0', 'Regenerate with the approved FFmpeg 9.0 muxer')
            subprocess.run(['ffmpeg', '-nostdin', '-y', '-loglevel', 'warning', '-threads', '1',
                            '-i', asset, '-map', '0:v:0', '-map', '0:a:0', '-codec', 'copy',
                            '-movflags', '+frag_keyframe+default_base_moof+delay_moov',
                            '-use_editlist', '1', path], check=True)
        else:
            # Git may check out these text files with CRLF on Windows.
            stored = destination.read_text(encoding='utf-8').encode()
            require(hashlib.sha256(stored).hexdigest() == approval['index_sha256'],
                    'Movie index differs from release approval')
            record = sidecar.read_text(encoding='utf-8').encode()
            require(record == provenance(stored, digest, asset), 'Stale index or provenance')
            with path.open('wb') as target:
                target.writelines(reconstruct(movie, json.loads(stored)))

        mapping = map_packets(probe(asset), probe(path), approval['reviewed_frames'])
        with path.open('rb') as remux:
            description = SOURCE.replace(MOVIE.as_posix(), asset.as_posix())
            index = describe(movie, remux, mapping, digest, seconds, description)
            remux.seek(0)
            for block in reconstruct(movie, index):
                require(block == remux.read(len(block)), 'Reconstruction differs from fragmented MP4')
        data = (json.dumps(index, separators=(',', ':')) + '\n').encode()
        if write:
            record = provenance(data, digest, asset)
            destination.write_bytes(data)
            sidecar.write_bytes(record)
        else:
            require(data == stored, 'Index differs from verified packet layout')
        print(f"{destination}: {len(index['segments'])} fragments, {len(data)} bytes, source {digest}")
    return hashlib.sha256(data).hexdigest()


def run(write, keys=False):
    approval = json.loads(Path('data/film-release.json').read_bytes())
    if keys:
        seconds = json.loads(Path('data/audio/keys.json').read_bytes())['seconds']
        return verify_index(MOVIE.with_name('meanwhile-in-the-keys.mp4'), approval['keys'], seconds, write)
    seconds = json.loads(Path('data/cinema.json').read_bytes())['screen']['seconds']
    return verify_index(MOVIE, approval, seconds, write)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    action = parser.add_mutually_exclusive_group(required=True)
    action.add_argument('--write', action='store_true')
    action.add_argument('--check', action='store_true')
    parser.add_argument('--keys', action='store_true')
    args = parser.parse_args()
    run(args.write, args.keys)
