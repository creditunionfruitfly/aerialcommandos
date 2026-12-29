import assert from 'node:assert/strict'
import { spawnSync } from 'node:child_process'
import { copyFileSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs'
import { dirname, join, resolve } from 'node:path'
import test from 'node:test'

test('Tampa Bay checks work offline without loading any other theater', t => {
  const root = resolve(import.meta.dirname, '../..')
  const raw = join(root, 'art/map/raw')
  mkdirSync(raw, { recursive: true })
  const fixture = mkdtempSync(join(raw, 'check-'))
  t.after(() => rmSync(fixture, { recursive: true, force: true }))
  const stage = name => {
    const file = join(fixture, name)
    mkdirSync(dirname(file), { recursive: true })
    copyFileSync(join(root, name), file)
    return file
  }
  const program = stage('tools/map/check.mjs')
  const dir = 'theaters/florida'
  const manifest = stage(dir + '/manifest.json')
  const grid = stage('data/world/tampa.tint')
  stage('data/world/riverfront.json')
  stage('data/world/stream.json')
  const original = readFileSync(manifest)
  const index = JSON.parse(original)
  const ids = ['skyway', 'lower-bay', 'gulfport', 'channel', 'tampa']
  for (const id of ids) stage(dir + '/' + id + '.tile')
  const run = (...args) => spawnSync(process.execPath, [program, ...args], {
    cwd: fixture, encoding: 'utf8', env: { ...process.env, PYTHON: join(fixture, 'no-python') }
  })
  const verify = () => run('--theater', 'tampa-bay')
  const reject = pattern => {
    const result = verify()
    assert.notEqual(result.status, 0)
    assert.match(result.stderr, pattern)
  }

  const good = verify()
  assert.equal(good.status, 0, good.stderr)
  assert.match(good.stdout, /65536 riverfront cells/)
  assert.match(good.stdout, /Verified 5 tiles/)
  assert.match(good.stdout, /5 shared borders/)
  assert.equal(run('--theater', 'other').status, 2)
  assert.equal(run('--theater', 'tampa-bay', '--chart', '--rebuild').status, 2)
  assert.equal(run('--theater', 'tampa-bay', '--theater', 'tampa-bay').status, 2)

  for (const tile of index.tiles.filter(tile => ids.includes(tile.id))) {
    const pointer = ['version https://git-lfs.github.com/spec/v1', 'oid sha256:' + tile.sha256,
                     'size ' + tile.bytes, ''].join('\n')
    writeFileSync(join(fixture, dir, tile.id + '.tile'), pointer)
  }
  assert.match(verify().stdout, /5 LFS pointers/)
  const damaged = JSON.parse(original)
  damaged.tiles.find(tile => tile.id === 'skyway').edges.east = '0'.repeat(64)
  writeFileSync(manifest, JSON.stringify(damaged))
  reject(/East border mismatch/)
  writeFileSync(manifest, original)

  const north = JSON.parse(original)
  north.tiles.find(tile => tile.id === 'channel').edges.north = '0'.repeat(64)
  writeFileSync(manifest, JSON.stringify(north))
  reject(/South border mismatch/)
  writeFileSync(manifest, original)

  index.grids.tampa.inputs.push('unrecorded')
  writeFileSync(manifest, JSON.stringify(index))
  reject(/Missing map sources/)
  writeFileSync(manifest, original)

  writeFileSync(join(fixture, dir, 'tampa.tile'), 'truncated')
  reject(/Checksum or size mismatch/)
  stage(dir + '/tampa.tile')
  const pixels = readFileSync(grid)
  pixels[10] ^= 1
  writeFileSync(grid, pixels)
  reject(/Tampa relief/)
})
