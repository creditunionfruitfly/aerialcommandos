import assert from 'node:assert/strict'
import { spawnSync } from 'node:child_process'
import { copyFileSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs'
import { dirname, join, resolve } from 'node:path'
import test from 'node:test'
import { spectrum } from '../../tools/sea/spectrum.mjs'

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

test('wave inputs are checked before emitting either physics or shader tables', () => {
  const source = name => JSON.parse(readFileSync(join(import.meta.dirname, '../../data/sea', name + '.json')))
  const inputs = ['fort-loofah', 'tampa-bay', 'style'].map(source)
  const { table, maximum, lakeRms, gulfRms } = spectrum(...inputs)
  assert.equal(table.length, inputs[0].waves.length)
  assert.ok(maximum <= inputs[2].mesh.max_displacement_m)
  assert.equal(+lakeRms.toFixed(5), inputs[2].review.lake_rms_m)
  assert.equal(+gulfRms.toFixed(5), inputs[2].review.gulf_rms_m)
  const reject = (change, pattern) => {
    const copy = structuredClone(inputs)
    change(...copy)
    assert.throws(() => spectrum(...copy), pattern)
  }
  reject(l => { l.depth_m = 0 }, /depth_m/)
  reject(l => { l.waves = [] }, /Missing sea waves/)
  reject(l => { l.waves.pop() }, /share a lattice/)
  reject((l, g) => { delete g.waves[0].height_m }, /height_m/)
  reject(l => { l.waves[0].height_m = -1 }, /height_m/)
  reject(l => { l.waves[0].steepness = Infinity }, /Invalid carrier/)
  reject((l, g) => { g.waves[0].phase_rad += 1 }, /unaligned/)
  reject((l, g) => { l.waves.reverse(); g.waves.reverse() }, /descending/)
  reject((l, g) => {
    // Does not change the nearest integer carrier or its length.
    for (const state of [l, g]) state.waves[0].heading_deg += .0001
  }, /heading or length/)
  reject((l, g, s) => { s.field.front_south[2] = 0 }, /drift/)
  reject((l, g, s) => { s.field.bend_m[1] = -2 }, /bend_m/)
  reject((l, g, s) => { s.field.envelope.pop() }, /envelope/)
  reject((l, g, s) => { s.surface.grain[2] += .5 }, /grain/)
  reject((l, g, s) => { s.surface.broad = [0, 0, 16] }, /wrap/)
  reject((l, g, s) => { s.surface.footprint_scale[0] = NaN }, /footprint_scale/)
  reject((l, g, s) => { s.surface.patch_fade = 1 }, /filter transition/)
  reject((l, g, s) => { s.shore.shore_span_m.reverse() }, /shore_span_m/)
  reject((l, g, s) => { s.shore.shore_grade_m = [1, 1 + Number.EPSILON] }, /shore_grade_m/)
  reject((l, g, s) => { s.shore.shore_silt.pop() }, /shore_silt/)
  reject((l, g, s) => { s.shore.shore_roughness = 0 }, /shore_roughness/)
  reject((l, g, s) => { s.field.bend_m[2] *= 100 }, /Folded/)
  reject((l, g, s) => { s.mesh.max_displacement_m *= .75 }, /bounds/)
  reject((l, g) => { for (const wave of g.waves) wave.height_m *= .5 }, /RMS/)
})

test('wind bands move across the pass while finer glints drift independently', () => {
  const json = name => JSON.parse(readFileSync(join(import.meta.dirname, '../..', name)))
  const { field, review, surface: s } = json('data/sea/style.json')
  const { fps, steps } = json('tests/flights/sea-motion.json')
  const seconds = steps.reduce((frames, step) => frames + (step.frames ?? 0), 0) / fps
  const [x, y, speed] = s.wind
  const cellsPerSecond = ([a, b, count], scale) =>
    Math.hypot(x, y) * speed * scale * Math.hypot(a, b) * count / field.period_m
  // Direct translation at a fixed point, before bending, phase modulation or camera travel.
  const gust = cellsPerSecond(s.gust, 1)
  assert.ok(gust * seconds >= 1, 'Gust should cross its own width during the flight')
  for (const rate of [gust, cellsPerSecond(s.broad, 1), cellsPerSecond(s.fleck, s.wind_shear),
                      cellsPerSecond(s.choplets, s.micro_drift[0]), cellsPerSecond(s.grain, s.micro_drift[1]),
                      s.ripple_speed / (2 * Math.PI), speed / (2 * Math.PI)])
    assert.ok(rate > 0 && rate <= review.max_pattern_hz, 'Check wind speed against patch size')
  // A quarter turn on a square lattice also aligns the two sets of glints.
  const [a, b] = s.gust, [c, d] = s.fleck
  assert.ok(a * d !== b * c && a * c !== -b * d, 'Flecks should cross gust rows')
  assert.notEqual(s.wind_shear, 1)
})

test('regional extensions and pin approaches fit their surveys without adding launch requests', () => {
  const root = resolve(import.meta.dirname, '../..')
  const json = name => JSON.parse(readFileSync(join(root, name), 'utf8'))
  const { tiles, grids } = json('theaters/florida/manifest.json')
  const { regions, lod, base } = json('data/world/stream.json')
  const { pois, theaters } = json('data/pois.json')
  const { simulation } = json('data/play.json')
  const home = theaters.find(site => site.id === 'fort-loofah').center
  assert.deepEqual(tiles.filter(t => t.ring === 'base').map(t => t.id), [base])
  const seen = new Set()
  const extra = regions.extensions.flatMap(group => {
    const cells = (members, original) => members.map(([x, y]) => ({
      id: `region-${x}-${y}`, west: x * regions.edge_m, north: (y + 1) * regions.edge_m,
      grid: original ? 'regions-' + Math.floor(x / 4) * 4 * regions.edge_m : group.id, pins: []
    }))
    return [...cells(group.reuse, true), ...cells(group.tiles, false)]
  })
  const requested = [...regions.coasts.tiles, ...extra]
  assert.equal(new Set(requested.map(row => row.id)).size, requested.length)
  assert.equal(tiles.filter(t => t.ring === 'region').length, requested.length + regions.tiles.length)
  for (const row of requested) {
    const t = tiles.find(tile => tile.id === row.id)
    assert.equal(t.ring, 'region')
    assert.equal(t.grid, row.grid ?? row.id)
    assert.deepEqual([t.west, t.north, t.step_m], [row.west, row.north, regions.step_m])
    assert.equal((t.cols - 1) * t.step_m, regions.edge_m)
    assert.equal(t.rows, t.cols)
    assert.ok(t.waterSamples > 0 && t.waterSamples <= t.rows * t.cols)
    if (row.pins.length) assert.ok(t.waterSamples < t.rows * t.cols)
    assert.ok(grids[t.grid].inputs.includes('nlcd/' + t.grid + '.tif'))
    assert.ok(grids[t.grid].inputs.some(source => source.startsWith('3dep/')))
    const east = t.west + regions.edge_m, south = t.north - regions.edge_m
    const dx = Math.max(0, t.west - home.east_m, home.east_m - east)
    const dy = Math.max(0, south - home.north_m, home.north_m - t.north)
    assert.ok(Math.hypot(dx, dy) > lod.region_lead_m + lod.cache_margin_m)
    for (const neighbor of tiles.filter(tile => tile.ring === 'region' && tile !== t)) {
      assert.ok(Math.abs(t.west - neighbor.west) >= regions.edge_m ||
                Math.abs(t.north - neighbor.north) >= regions.edge_m, row.id + ' overlaps ' + neighbor.id)
    }
    for (const pin of row.pins) {
      assert.ok(!seen.has(pin))
      seen.add(pin)
      const { east_m, north_m } = pois.find(site => site.id === pin)
      const margin = Math.min(east_m - t.west, east - east_m, t.north - north_m,
                              north_m - simulation.approach_offset_m - south)
      assert.ok(margin > lod.region_blend_m, pin + ' crossed the region fade')
    }
  }
})
