// Compare the closing colour and brightness of the film with live briefing
// captures. All values are in linear display RGB after the original grade.
import { strict as assert } from 'node:assert'
import { spawnSync } from 'node:child_process'
import { readFileSync } from 'node:fs'
import { parseArgs } from 'node:util'

const read = name => JSON.parse(readFileSync('data/art/' + name + '.json', 'utf-8'))
const settings = read('screening')
const [width, height] = read('opening').delivery
const [x, y, span, tall] = read('routes').hangar.title_reserve
const areas = { ...settings.handoff,
  title: [x / width, y / height, (x + span) / width, (y + tall) / height] }
const [w, h] = settings.frame
const [toe, slope, offset, exponent] = settings.curve
const rgb = Array.from({ length: 256 }, (_, i) => {
  const u = i / 255
  return u <= toe ? u / slope : ((u + offset) / (1 + offset)) ** exponent
})
const luma = ([r, g, b]) => settings.luma[0] * r + settings.luma[1] * g + settings.luma[2] * b

function quantile (values, position) {
  const sorted = Array.from(values).sort((a, b) => a - b)
  const index = (sorted.length - 1) * position
  const lo = Math.floor(index), k = index - lo
  return (1 - k) * sorted[lo] + k * sorted[Math.ceil(index)]
}

function measure (file) {
  const ffmpeg = process.env.FFMPEG_PATH || 'ffmpeg'
  const filter = 'scale=' + w + ':' + h + ':flags=area,format=rgb24'
  const proc = spawnSync(ffmpeg, ['-nostdin', '-v', 'error', '-threads', '1',
    '-filter_threads', '1', '-i', file, '-map', '0:v:0', '-vf', filter, '-frames:v', '1',
    '-threads', '1', '-f', 'rawvideo', 'pipe:1'])
  if (proc.error) throw proc.error
  assert.equal(proc.status, 0, proc.stderr.toString())
  assert.equal(proc.stdout.length, w * h * 3)
  const values = Float32Array.from(proc.stdout, v => rgb[v])
  const regions = {}
  for (const [name, bounds] of Object.entries(areas)) {
    const [x0, y0, x1, y1] = bounds.map((v, i) => Math.round(v * (i % 2 ? h : w)))
    const levels = []
    const sum = [0, 0, 0]
    for (let y = y0; y < y1; ++y) {
      for (let x = x0; x < x1; ++x) {
        const i = 3 * (y * w + x)
        for (let channel = 0; channel < 3; ++channel) sum[channel] += values[i + channel]
        levels.push(luma(values.subarray(i, i + 3)))
      }
    }
    const [r, g, b] = sum.map(x => x / levels.length)
    regions[name] = { r, g, b, mean: luma([r, g, b]), median: quantile(levels, 0.5), p95: quantile(levels, 0.95) }
  }
  return { file, regions }
}

function median (frames) {
  const result = {}
  for (const [name, values] of Object.entries(frames[0].regions)) {
    result[name] = {}
    for (const key in values) result[name][key] = quantile(frames.map(v => v.regions[name][key]), 0.5)
  }
  return result
}

const { values } = parseArgs({ options: {
  film: { type: 'string', multiple: true },
  game: { type: 'string', multiple: true }
} })
assert.ok(values.film?.length && values.game?.length, 'Supply at least one --film and one --game PNG')
const film = values.film.map(measure)
const game = values.game.map(measure)
const before = median(film), after = median(game)
const delta = {}
for (const name of Object.keys(before)) {
  const a = before[name], b = after[name]
  const stops = (x, y) => x * y > 0 ? Math.log2(y / x) : null
  delta[name] = { mean: stops(a.mean, b.mean), median: stops(a.median, b.median),
    red: stops(a.r, b.r), green: stops(a.g, b.g), blue: stops(a.b, b.b) }
}
console.log(JSON.stringify({ before, after, stopChange: delta, film, game },
  (key, value) => typeof value === 'number' ? Number(value.toFixed(5)) : value, 2))
