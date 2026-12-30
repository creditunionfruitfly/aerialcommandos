// Review the actual graded image sequence or an encoded cut including titles.
// Use FFmpeg's single-thread decoder so this can run alongside a render batch.
import { strict as assert } from 'node:assert'
import { spawn } from 'node:child_process'
import { readFileSync } from 'node:fs'
import { fileURLToPath } from 'node:url'
import { resolve } from 'node:path'
import { parseArgs } from 'node:util'

const data = name => JSON.parse(readFileSync('data/art/' + name + '.json', 'utf8'))
const film = data('opening')
const review = data('screening')
const [w, h] = review.frame
const [columns, rows] = review.zones
const count = w * h
const [toe, slope, offset, exponent] = review.curve
const linear = Array.from({ length: 256 }, (_, i) => {
  const u = i / 255
  return u <= toe ? u / slope : ((u + offset) / (1 + offset)) ** exponent
})
const area = new Uint8Array(count)
for (let i = 0; i < count; ++i) {
  area[i] = Math.floor(i % w * columns / w) + columns * Math.floor(Math.floor(i / w) * rows / h)
}

// Count direction reversals at each screen sample. Keeping the running
// extreme catches a slow ramp spanning multiple frames. A sliding history
// avoids losing a flash at the boundary between two integral seconds.
export class Reversals {
  constructor (contrast) {
    this.contrast = contrast
    this.high = new Float32Array(count)
    this.low = new Float32Array(count)
    this.direction = new Int8Array(count)
    this.total = new Uint8Array(count)
    this.recent = Array.from({ length: film.fps }, () => new Uint8Array(count))
    this.regions = new Uint32Array(columns * rows)
    this.concurrent = new Uint32Array(columns * rows)
    this.windows = []
    this.peakConcurrentArea = 0
    this.peakConcurrentZone = 0
    this.frames = 0
    this.peakArea = 0
    this.peakZone = 0
    this.peakFrame = 0
    this.issues = []
    this.maxCycles = 0
  }

  push (pixels, qualifiedUntil) {
    const { high, low, direction, total, contrast, regions } = this
    const slot = this.recent[this.frames % film.fps]
    const previous = this.recent[(this.frames + film.fps - 1) % film.fps]
    this.frames++
    if (this.frames === 1) {
      high.set(pixels)
      low.set(pixels)
      return
    }
    regions.fill(0)
    this.concurrent.fill(0)
    let now = 0
    let whole = 0
    let peak = 0
    const trigger = 2 * (review.max_flashes + 1)
    for (let i = 0; i < count; ++i) {
      const v = pixels[i]
      high[i] = Math.max(high[i], v)
      low[i] = Math.min(low[i], v)
      const turn = direction[i] <= 0 && v - low[i] >= contrast ? 1
        : direction[i] >= 0 && high[i] - v >= contrast ? -1 : 0
      total[i] -= slot[i]
      slot[i] = turn ? 1 : 0
      if (turn) {
        direction[i] = turn
        high[i] = low[i] = v
        total[i]++
      }
      if (qualifiedUntil && qualifiedUntil[i] < this.frames) continue
      peak = Math.max(peak, total[i])
      if (total[i] >= trigger) {
        whole++
        regions[area[i]]++
        // The union of all samples over a full second can include unrelated
        // highlights that pass in succession. Keep that audit and measure the
        // area actually changing at this exposure or the one immediately before.
        if (turn || previous[i]) {
          now++
          this.concurrent[area[i]]++
        }
      }
    }
    const screen = whole / count
    const zone = Math.max(...regions) * regions.length / count
    this.maxCycles = Math.max(this.maxCycles, peak >> 1)
    if (screen > this.peakArea || zone > this.peakZone) this.peakFrame = this.frames
    this.peakArea = Math.max(this.peakArea, screen)
    this.peakZone = Math.max(this.peakZone, zone)
    const adjacent = now / count
    const local = Math.max(...this.concurrent) * regions.length / count
    this.peakConcurrentArea = Math.max(this.peakConcurrentArea, adjacent)
    this.peakConcurrentZone = Math.max(this.peakConcurrentZone, local)
    if (adjacent >= review.screen_area || local >= review.zone_area) this.issues.push(this.frames)
    if (screen >= review.screen_area || zone >= review.zone_area) {
      this.windows.push({ end: this.frames, cell: regions.indexOf(Math.max(...regions)), screen, zone, adjacent, local })
    }
  }

  result () {
    const { maxCycles, peakArea, peakZone, peakFrame, peakConcurrentArea, peakConcurrentZone, windows, issues } = this
    return { maxCycles, peakArea, peakZone, peakFrame, peakConcurrentArea, peakConcurrentZone, windows, issues }
  }
}

export class Scan {
  constructor (first = 1) {
    this.first = first
    this.highlights = []
    this.general = new Reversals(review.contrast)
    this.red = new Reversals(review.red_contrast)
    this.frames = 0
    this.luma = new Float32Array(count)
    this.redExcess = new Float32Array(count)
    this.redUntil = new Uint32Array(count)
    this.deltas = []
    this.means = []
  }

  push (rgb) {
    assert.equal(rgb.length, count * 3)
    const [a, b, c] = review.luma
    let sum = 0
    let delta = 0
    let bright = 0
    let white = 0
    for (let i = 0; i < count; ++i) {
      const r = linear[rgb[3 * i]], g = linear[rgb[3 * i + 1]], blue = linear[rgb[3 * i + 2]]
      const y = a * r + b * g + c * blue
      if (y >= review.highlight) bright++
      if (y >= review.white) white++
      delta += Math.abs(y - this.luma[i])
      this.luma[i] = y
      // Measure red contrast continuously. Switching the value to zero on
      // either side of a hue boundary would manufacture a sudden transition.
      // Qualify the whole rolling second if this sample is saturated at any
      // point, including the exposure at its leading edge.
      this.redExcess[i] = Math.max(0, r - g - blue)
      if (r > 0 && r >= review.saturated * (r + g + blue)) this.redUntil[i] = this.frames + 1 + film.fps
      sum += y
    }
    this.general.push(this.luma)
    this.red.push(this.redExcess, this.redUntil)
    this.deltas.push(this.frames ? delta / count : 0)
    this.means.push(sum / count)
    this.highlights.push({ bright: bright / count, white: white / count })
    this.frames++
  }

  report (markers = film.markers) {
    const through = this.first + this.frames - 1
    const ranges = Object.entries(markers).filter(([, [a, b]]) => a <= through && b >= this.first)
    const shots = ranges.map(([name, [a, b]]) => {
      const first = Math.max(this.first, a), last = Math.min(through, b)
      const lo = first - this.first, hi = last - this.first
      const levels = this.means.slice(lo, hi + 1)
      const jumps = []
      const held = []
      const peaks = {}
      for (let i = lo; i <= hi; ++i) {
        const frame = i + this.first
        const { bright, white } = this.highlights[i]
        const step = i === lo ? 0 : bright - this.highlights[i - 1].bright
        for (const [key, fraction] of Object.entries({ bright, white, rise: step, drop: -step })) {
          if (fraction > (peaks[key]?.fraction ?? 0)) peaks[key] = { frame, fraction }
        }
        if (i === lo) continue
        const delta = this.deltas[i]
        const previous = this.deltas.slice(Math.max(lo + 1, i - review.rolling_frames), i).sort((x, y) => x - y)
        if (!delta) held.push(frame)
        if (delta > review.jump && delta > previous[previous.length >> 1] * review.jump_ratio) jumps.push(frame)
      }
      return { name, first, last, jumps, held, peaks,
        low: Math.min(...levels), high: Math.max(...levels), firstLevel: levels[0], lastLevel: levels.at(-1) }
    })
    const offset = result => {
      const at = f => this.first + f - 1
      return { ...result, peakFrame: result.peakFrame ? at(result.peakFrame) : 0,
        windows: result.windows.map(w => ({ ...w, end: at(w.end) })), issues: result.issues.map(at) }
    }
    const general = offset(this.general.result())
    const red = offset(this.red.result())
    return { frames: this.frames, general, red, shots, ok: !general.issues.length && !red.issues.length }
  }
}

// Camera PNGs are already in display sRGB. The delivery movie has a
// limited-range 709 matrix and transfer. Convert it before the same area
// average and luminance calculation, keeping the plain decoder available.
export function decodeFilter (bt709) {
  const transfer = bt709
    ? 'zscale=matrixin=709:rangein=limited:transferin=709:primariesin=709:' +
      'matrix=gbr:range=full:transfer=iec61966-2-1:primaries=709:dither=error_diffusion,format=gbrp,'
    : ''
  return transfer + 'scale=' + w + ':' + h + ':flags=area,format=rgb24'
}

async function run () {
  const { values } = parseArgs({ options: {
    keys: { type: 'boolean' }, video: { type: 'string' }, sequence: { type: 'string' }, bt709: { type: 'boolean' },
    from: { type: 'string' }, through: { type: 'string' }
  } })
  const timeline = values.keys ? data('keys') : film
  assert.equal(timeline.fps, film.fps, 'Flash windows use the common cinema frame rate')
  const first = Number(values.from ?? 1)
  const last = Number(values.through ?? timeline.end)
  const frames = last - first + 1
  assert.ok(Number.isInteger(first) && Number.isInteger(last) && first >= 1 && frames > 0 && last <= timeline.end)
  assert.ok(!values.video || (!values.sequence && first === 1), 'Start at frame one for video')
  assert.ok(!values.bt709 || values.video, 'Use --bt709 on a tagged delivery video only')
  const sequence = values.keys ? 'film/frames/keys/delivery/%05d.png' : 'film/frames/delivery/%05d.png'
  const file = values.video ?? values.sequence ?? sequence
  const options = ['-nostdin', '-v', 'error', '-threads', '1', '-filter_threads', '1']
  if (!values.video) options.push('-framerate', String(film.fps), '-start_number', String(first), '-start_number_range', '1')
  options.push('-i', file, '-map', '0:v:0', '-vf', decodeFilter(values.bt709),
    '-threads', '1', '-fps_mode', 'passthrough', '-an')
  if (!values.video || values.through) options.push('-frames:v', String(frames))
  const proc = spawn(process.env.FFMPEG_PATH || 'ffmpeg', [...options, '-f', 'rawvideo', 'pipe:1'],
    { stdio: ['ignore', 'pipe', 'inherit'] })
  const exit = new Promise((resolve, reject) => {
    proc.once('error', reject)
    proc.once('close', resolve)
  })
  const scan = new Scan(first)
  const bytes = Buffer.alloc(count * 3)
  let offset = 0
  for await (const chunk of proc.stdout) {
    for (let start = 0; start < chunk.length;) {
      const size = chunk.copy(bytes, offset, start)
      start += size
      offset += size
      if (offset === bytes.length) {
        scan.push(bytes)
        offset = 0
      }
    }
  }
  assert.equal(await exit, 0, 'FFmpeg stopped early')
  assert.equal(offset, 0)
  assert.equal(scan.frames, frames, 'Unexpected number of frames')
  const report = scan.report(timeline.markers)
  console.log(JSON.stringify({ file, bt709: values.bt709, ...report }, null, 2))
  if (!report.ok) process.exitCode = 1
}

if (resolve(process.argv[1]) === fileURLToPath(import.meta.url)) await run()
