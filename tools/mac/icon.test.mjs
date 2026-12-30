import { test } from 'node:test'
import assert from 'node:assert/strict'
import { execFileSync } from 'node:child_process'
import { mkdtempSync, readFileSync, readdirSync, rmSync } from 'node:fs'
import { join } from 'node:path'
import { Resvg } from '@resvg/resvg-js'
import { icon, writeIconset } from './icon.mjs'

function pixels(png, size) {
  assert.equal(png.readUInt32BE(16), size)
  assert.equal(png.readUInt32BE(20), size)
  const svg = `<svg xmlns="http://www.w3.org/2000/svg" width="${size}" height="${size}">
    <image width="${size}" height="${size}" href="data:image/png;base64,${png.toString('base64')}"/>
  </svg>`
  return new Resvg(svg, { font: { loadSystemFonts: false } }).render().pixels
}

test('Finder drawings retain bright wings at 16, teal glass at 32 and a glint at 64 px', () => {
  const sample = (size, x, y) => {
    const rgba = pixels(icon(size), size)
    const pos = (y * size + x) * 4
    return [...rgba.subarray(pos, pos + 4)]
  }
  for (const [x, y] of [[5, 6], [9, 10]]) assert.deepEqual(sample(16, x, y), [255, 253, 224, 255])
  const [r, g, b] = sample(32, 21, 11)
  assert.ok(g > 150 && b > 150 && r < 80)
  assert.ok(sample(64, 42, 22).every(c => c > 190))
  assert.throws(() => icon(0), RangeError)
  assert.throws(() => icon(1.5), RangeError)
})

test('the browser ships the 32 px drawing', () => {
  assert.deepEqual(readFileSync(new URL('../../art/ui/app-icon.png', import.meta.url)), icon(32))
})

test('the Mac iconset carries every standard and Retina entry through iconutil', t => {
  const work = mkdtempSync(join(import.meta.dirname, '.icon-test-'))
  t.after(() => rmSync(work, { recursive: true, force: true }))
  const source = join(work, 'Tangent.iconset')
  let packed = source
  writeIconset(source)
  if (process.platform === 'darwin') {
    const icns = join(work, 'Tangent.icns')
    packed = join(work, 'Extracted.iconset')
    execFileSync('iconutil', ['-c', 'icns', source, '-o', icns])
    execFileSync('iconutil', ['-c', 'iconset', icns, '-o', packed])
  }
  assert.equal(readdirSync(packed).length, 10)
  for (const points of [16, 32, 128, 256, 512]) for (const scale of [1, 2]) {
    const file = 'icon_' + points + 'x' + points + (scale === 2 ? '@2x' : '') + '.png'
    const size = points * scale
    const sourcePng = readFileSync(join(source, file))
    assert.deepEqual(sourcePng, icon(size))
    const expected = pixels(sourcePng, size)
    const result = pixels(readFileSync(join(packed, file)), size)
    assert.equal(result[3], 0)
    assert.equal(result[(size * size / 2 + size / 2) * 4 + 3], 255)
    // iconutil's 1× ARGB entries can change RGB on partially covered edge pixels.
    for (let i = 3; i < result.length; i += 4) {
      assert.equal(result[i], expected[i], file)
      if (expected[i] === 255) assert.equal(result.readUInt32LE(i - 3), expected.readUInt32LE(i - 3), file)
    }
  }
})
