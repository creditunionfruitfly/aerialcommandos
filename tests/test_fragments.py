"""Check the movie index without a decoder, FFmpeg or an LFS download."""
from base64 import b64decode
from copy import deepcopy
import hashlib
from io import BytesIO
import json
from pathlib import Path
import struct
import sys
import unittest
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / 'tools/film'))
import fragments as film
import keys


def box(kind, data=b''):
    return struct.pack('>I4s', len(data) + 8, kind) + data


class SecondFeature(unittest.TestCase):
    """Reject an incomplete cut before launching an encoder or a decoder."""

    def setUp(self):
        self.temp = TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.ledger = self.root/'film/keys-manifest.json'
        self.ledger.parent.mkdir()
        profile = self.root/'data/art/keys-print.json'
        profile.parent.mkdir(parents=True)
        profile.write_text('{"production":{"samples":5}}', encoding='utf-8')
        self.record = {k: keys.film[k] for k in ('fps', 'end', 'black', 'master', 'delivery')}
        self.record.update(columns=['frame', 'negative', 'grade', 'master', 'delivery'],
                           samples=5, camera=keys.film['markers'], grade=keys.film['render']['view'],
                           engine=keys.film['render']['engine'], paths=dict(delivery='film/%05d.png'),
                           frames=[[n, '', '', '', hashlib.sha256(bytes([0])).hexdigest()]
                                   for n in range(1, keys.count+1)])

    def reject(self, problem):
        self.ledger.write_text(json.dumps(self.record), encoding='utf-8')
        with self.assertRaisesRegex(ValueError, problem):
            keys.verify_source(self.root)

    def test_only_the_signed_camera_edit_and_final_quality(self):
        for key, bad, problem in [('samples', 1, 'sampling'), ('camera', {}, 'camera edit'),
                                  ('master', keys.film['delivery'], 'Frame size'),
                                  ('frames', self.record['frames'][:-1], 'Partial picture')]:
            with self.subTest(key=key):
                original = self.record[key]
                self.record[key] = bad
                self.reject(problem)
                self.record[key] = original

    def test_changed_and_reordered_delivery_plates(self):
        (self.root/'film/00001.png').write_bytes(bytes([0]))
        (self.root/'film/00002.png').write_bytes(bytes([1]))
        self.reject('Wrong plate 2')
        self.record['frames'][0][0] = 2
        self.reject('Expected plate 1, found 2')


class FilmFragments(unittest.TestCase):
    def setUp(self):
        # Two video frames, three audio packets, then a short final group.
        ftyp = box(b'ftyp')
        init = ftyp + box(b'moov', box(b'avcC', bytes.fromhex('01640029')))
        first = box(b'moof') + box(b'mdat', b'ABCGdefhi')
        last = box(b'moof') + box(b'mdat', b'JKl')
        self.fragmented = init + first + last
        self.remux = BytesIO(self.fragmented + box(b'mfra'))
        self.movie = BytesIO(ftyp + box(b'moov') + box(b'free') + box(b'mdat', b'ABCdefGhiJKl'))
        self.start, _ = film.media(self.movie)
        a = len(init) + 16
        b = a + len(first)
        self.packets = {a: (self.start, 3, True), a+3: (self.start+6, 1, False),
                        a+4: (self.start+3, -2, True), a+6: (self.start+5, -1, True),
                        a+7: (self.start+7, -2, True), b: (self.start+9, 2, True),
                        b+2: (self.start+11, -1, True)}
        self.index = film.describe(self.movie, self.remux, self.packets.copy(), 'fixture', 1)

    def test_exact_bytes_and_omitted_seek_table(self):
        first, final = self.index['segments']
        self.assertEqual([first['runs'], final['runs']], [[3, -3, 1, -2], [2, -1]])
        self.assertEqual([first['offset'], final['offset']], [self.start, self.start + 9])
        self.assertEqual(b''.join(film.reconstruct(self.movie, self.index)), self.fragmented)
        self.assertEqual(self.index['type'], 'video/mp4; codecs="avc1.640029,mp4a.40.2"')

    def test_packet_gaps_overlaps_and_non_keyframe_starts(self):
        pos = min(self.packets)
        for change in (None, (self.start-1, 3, True), (self.start+1, 3, True), (self.start, 3, False)):
            packets = self.packets.copy()
            del packets[pos]
            if change:
                packets[pos] = change
            with self.subTest(change=change), self.assertRaises(ValueError):
                film.describe(self.movie, self.remux, packets, 'fixture', 1)
        with self.assertRaises(ValueError):
            film.describe(self.movie, BytesIO(self.fragmented[:-1]), self.packets, 'fixture', 1)

    def test_alternate_picture_retains_its_own_source_name_and_duration(self):
        source = 'Original film/out/meanwhile-in-the-keys.mp4'
        index = film.describe(self.movie, self.remux, self.packets.copy(), 'second', 44, source)
        self.assertEqual(index['_source'], source)
        self.assertEqual(index['duration'], 44)
        self.assertEqual(index['sha256'], 'second')
        self.assertEqual(b''.join(film.reconstruct(self.movie, index)), self.fragmented)
        self.assertEqual(self.index['_source'], film.SOURCE)

    def test_bad_ranges_and_corrupt_base64(self):
        for updates in (dict(offset=self.start), dict(runs=[2]), dict(runs=[2, -2]),
                        dict(runs=[0, -3]), dict(header='invalid!')):
            index = deepcopy(self.index)
            index['segments'][1].update(updates)
            with self.subTest(updates=updates), self.assertRaises(ValueError):
                list(film.reconstruct(self.movie, index))

    def test_packet_identity_and_timing(self):
        video = dict(stream_index=0, pts=0, dts=-2, duration=1, flags='K__',
                     pos='32', size='3', data_hash='source video')
        audio = dict(stream_index=1, pts=-1, dts=-1, duration=1, flags='KD_', pos='35',
                     size='2', data_hash='source audio', side_data_list=[dict(skip_samples=1)])
        source = dict(streams=[dict(codec_tag_string='avc1'), dict(codec_tag_string='mp4a', profile='LC')],
                      packets=[video, audio])
        copy = dict(source, packets=[dict(video, pos='64'), dict(audio, pos='67', flags='K__')])
        self.assertEqual(film.map_packets(source, copy, 1), {64: (32, 3, True), 67: (35, -2, True)})
        for change in (dict(pts=1), dict(dts=1), dict(duration=2), dict(size='1'),
                       dict(data_hash='damaged'), dict(side_data_list=[])):
            altered = deepcopy(copy)
            altered['packets'][1].update(change)
            with self.subTest(change=change), self.assertRaises(ValueError):
                film.map_packets(source, altered, 1)
        with self.assertRaises(ValueError):
            film.map_packets(source, dict(copy, packets=[video]), 1)

    def test_published_ranges_cover_every_source_byte_after_header(self):
        release = json.loads((root/'data/film-release.json').read_bytes())
        self.assert_published(film.MOVIE, release)
        if 'keys' in release:
            self.assert_published(film.MOVIE.with_name('meanwhile-in-the-keys.mp4'), release['keys'])

    def assert_published(self, movie, approved):
        path = movie.with_suffix('.mse.json')
        data = (root / path).read_text(encoding='utf-8').encode()
        self.assertEqual(hashlib.sha256(data).hexdigest(), approved['index_sha256'])
        index = json.loads(data)
        self.assertEqual(index['sha256'], approved['sha256'])
        sidecar = (root / (str(path) + '.prov.yaml')).read_text(encoding='utf-8').splitlines()
        self.assertIn('sha256: ' + hashlib.sha256(data).hexdigest(), sidecar)
        self.assertIn('movie_sha256: ' + index['sha256'], sidecar)
        init = BytesIO(b64decode(index['init'], validate=True))
        self.assertEqual([tag for tag, _, _ in film.boxes(init)], [b'ftyp', b'moov'])
        pos = index['segments'][0]['offset']
        with (root / movie).open('rb') as source:
            pointer = source.read(160)
            if pointer.startswith(b'version https://git-lfs.github.com/spec/v1'):
                self.assertIn('oid sha256:' + index['sha256'], pointer.decode().splitlines())
                self.assertIn('size ' + str(index['size']), pointer.decode().splitlines())
            else:
                self.assertEqual(film.media(source), (pos, index['size']))
        for segment in index['segments']:
            self.assertEqual(segment['offset'], pos)
            header = b64decode(segment['header'], validate=True)
            self.assertEqual(struct.unpack('>I4s', header[:8]), (len(header)-8, b'moof'))
            length = sum(map(abs, segment['runs']))
            self.assertEqual(struct.unpack('>I4s', header[-8:]), (length+8, b'mdat'))
            pos += length
        self.assertEqual(pos, index['size'])


if __name__ == '__main__':
    unittest.main()
