// All stimuli are synthetic arrays held in memory. No flashing previews are produced.
import { strict as assert } from 'node:assert'
import { readFileSync } from 'node:fs'
import { Scan, decodeFilter } from './scan.mjs'

const { frame: [w, h] } = JSON.parse(readFileSync('data/art/screening.json', 'utf8'))
assert.equal(decodeFilter(false), 'scale=' + w + ':' + h + ':flags=area,format=rgb24')
assert.match(decodeFilter(true), /transferin=709.*transfer=iec61966-2-1.*format=gbrp,/)
assert.ok(decodeFilter(true).endsWith(decodeFilter(false)))
const black = Buffer.alloc(w * h * 3)
const gray = Buffer.alloc(w * h * 3, 128)
const left = Buffer.from(black)
const right = Buffer.from(black)
const red = Buffer.from(black)
for (let i = 0; i < w * h; ++i) {
  const half = i % w < w / 2 ? left : right
  half.fill(255, 3 * i, 3 * i + 3)
  red[3 * i] = 112
}

function scan (list) {
  const cut = new Scan()
  for (const image of list) cut.push(image)
  return cut.report()
}

const holds = Array(19).fill(black)
assert.ok(scan([...holds, gray, black, gray, black, gray, black]).ok)
const four = scan([...holds, gray, black, gray, black, gray, black, gray, black])
assert.deepEqual(four.general.issues, [27])
assert.equal(four.red.issues.length, 0)
assert.equal(four.ok, false)
assert.equal(scan([left, right, left, right, left, right, left, right, left]).ok, false)
const reds = scan([black, red, black, red, black, red, black, red, black])
assert.equal(reds.ok, false)
assert.deepEqual(reds.red.issues, [9])
assert.equal(reds.general.issues.length, 0)
// Adjacent amber pixels in the dawn grade straddle the saturation cutoff.
// Their red excess differs by less than .002 in linear space.
const color = rgb => Buffer.alloc(w * h * 3, Buffer.from(rgb))
const amber = [color([101, 52, 17]), color([97, 46, 10])]
const boundary = scan([...amber, ...amber, ...amber, ...amber, ...amber])
assert.ok(boundary.ok)
assert.equal(boundary.red.maxCycles, 0)
// An unsaturated change stays out of the red test unless that sample
// also includes a saturated exposure in the same rolling second.
const copper = color([96, 55, 0])
const warm = [copper, black, copper, black, copper, black, copper, black]
assert.ok(scan([black, ...warm]).ok)
assert.equal(scan([red, black, ...warm]).ok, false)
const ramp = [0, 74, 101, 74].map(x => Buffer.alloc(w * h * 3, x))
assert.ok(!scan([...ramp, ...ramp, ...ramp, ...ramp, black]).ok)
assert.ok(scan([gray, gray, black, gray, black, gray, black, ...holds, gray, black]).ok)
// Two distinct groups of small highlights pass through one zone with
// different timings. Preserve the whole-second candidate for visual review.
const group = offset => {
  const raw = Buffer.from(black)
  for (let i = 0; i < 6; ++i) {
    const p = 3 * (i * w + offset)
    raw.fill(255, p, p + 30)
  }
  const pairs = [raw, black, raw, black, raw, black, raw, black]
  return pairs
}
const sequential = scan([black, ...group(0), black, black, ...group(20)])
assert.ok(sequential.ok)
assert.ok(sequential.general.windows.length > 0)
assert.ok(sequential.general.peakZone > sequential.general.peakConcurrentZone)
const partial = new Scan(1677)
const visible = Buffer.alloc(w * h * 3, 255)
for (const frame of [black, visible, gray, black, visible, black, visible, black, visible, black]) partial.push(frame)
const [convoy, barracks] = partial.report().shots
assert.deepEqual([convoy.first, convoy.last, barracks.first, barracks.last], [1677, 1680, 1681, 1686])
assert.deepEqual(convoy.peaks.white, { frame: 1678, fraction: 1 })
assert.deepEqual(convoy.peaks.rise, { frame: 1678, fraction: 1 })
assert.deepEqual(convoy.peaks.drop, { frame: 1679, fraction: 1 })
assert.ok(partial.report().general.issues.includes(1686))
assert.equal(partial.report().general.windows.at(-1).end, 1686)
// The broadcast and the room use a second, shorter edit. The red and
// luminance windows continue across a cut, including a partial scan.
const keys = JSON.parse(readFileSync('data/art/keys.json', 'utf8'))
const lastKeys = keys.markers.K01_Keys[1]
const change = new Scan(lastKeys - 3)
for (const frame of [black, visible, black, visible, black, visible, black, visible, black]) change.push(frame)
const across = change.report(keys.markers)
assert.deepEqual(across.shots.map(s => [s.name, s.first, s.last]),
  [['K01_Keys', lastKeys - 3, lastKeys], ['K02_Screen', lastKeys + 1, lastKeys + 5]])
assert.equal(across.ok, false)
assert.deepEqual(across.general.issues, [lastKeys + 5])
const tail = new Scan(keys.black - 1)
tail.push(visible)
for (let i = keys.black; i <= keys.end; ++i) tail.push(black)
const ending = tail.report(keys.markers)
assert.ok(ending.ok)
assert.deepEqual(ending.shots.map(s => [s.name, s.last]), [['K07_Sigh', keys.end]])
assert.equal(ending.shots[0].peaks.drop.frame, keys.black)
console.log('Flash scan checks contrast, color boundaries, partial cuts and peak white area')
