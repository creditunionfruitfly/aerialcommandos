// Offline for artists and CI. Only an explicit statewide bake may fetch inputs.
import { createHash } from 'node:crypto'
import { readFileSync, readdirSync } from 'node:fs'
import { dirname, join, resolve } from 'node:path'
import { fileURLToPath } from 'node:url'
import { spawnSync } from 'node:child_process'

const root = resolve(dirname(fileURLToPath(import.meta.url)), '../..')
const here = join(root, 'theaters/florida')
const args = process.argv.slice(2)
const help = [
  'pnpm map                                     Verify the full map or Git LFS pointers offline',
  'pnpm map --theater tampa-bay                 Verify the 10 m Bay tiles and riverfront offline',
  'pnpm map --theater tampa-bay --rebuild       Restore the Bay assets from the local cache only',
  'pnpm map --rebuild                           Bake statewide tiles and fetch missing public inputs',
  'pnpm map --rebuild --chart                   Also bake the HUD chart and the coastal mask',
  '',
  'Rebuilds require the Python environment described in docs/references/tampa-bay.md.',
  'Activate it first or set PYTHON to its interpreter. Raw rasters stay in art/map/raw/.'
].join('\n')
function usage() {
  console.error(help)
  process.exit(2)
}
if (args.includes('--help')) {
  console.log(help)
  process.exit(0)
}
const option = args.indexOf('--theater')
const focused = option !== -1
if (focused && args.splice(option, 2)[1] !== 'tampa-bay') usage()
const chartRequested = args.includes('--chart')
if (args.some(arg => !['--rebuild', '--chart'].includes(arg)) || new Set(args).size !== args.length ||
    (chartRequested && (focused || !args.includes('--rebuild')))) usage()

function run(program, argv) {
  const result = spawnSync(program, argv, { stdio: 'inherit', cwd: root })
  if (result.error) {
    console.error(result.error.message)
    usage()
  }
  if (result.status !== 0) process.exit(result.status ?? 1)
}

if (args.includes('--rebuild')) {
  const python = process.env.PYTHON || (process.platform === 'win32' ? 'python' : 'python3')
  const script = focused ? 'tools/map/tampa.py' : 'tools/map/tiles.py'
  run(python, ['-B', script, ...(chartRequested ? ['--chart'] : [])])
  if (chartRequested) {
    run(python, ['-B', 'tools/map/coast.py'])
    run(process.execPath, ['tools/sea/build.mjs'])
  }
}

const sha = bytes => createHash('sha256').update(bytes).digest('hex')
const json = path => JSON.parse(readFileSync(join(root, path), 'utf8'))
const digest = /^[0-9a-f]{64}$/
const sources = records => {
  for (const item of records) {
    if (!digest.test(item.sha256) || !item.url.startsWith('https://')) throw Error('Invalid source ' + item.file)
  }
}
if (!focused) {
  run(process.execPath, ['tools/sea/build.mjs', '--check'])
  const chart = json('data/world/chart.sources.json')
  const coast = json('data/sea/coast.sources.json')
  const geography = json('data/sea/geography.json')
  if (sha(readFileSync(join(root, 'data/sea/coast.rle'))) !== coast.sha256 ||
      coast.max_error_deg.some(error => error > geography.map.max_error_deg)) throw Error('Coastal mask or projection changed')
  const { cover: town, relief: district } = json('data/world/lakefront.json')
  const grade = readFileSync(join(root, 'data/world/orlando.relief'))
  if (grade.length !== district.side ** 2 * 2 || sha(grade) !== district.digest) {
    throw Error('Orlando relief changed. Recheck the city survey.')
  }
  const urban = readFileSync(join(root, 'data/world/orlando.tint'))
  if (urban.length * 2 !== town.side ** 2 || town.palette.rgb.length !== 16 || sha(urban) !== town.digest) {
    throw Error('Orlando tint classes changed. Recheck the lake sources.')
  }
  if (sha(readFileSync(join(root, 'data/world/chart.rle'))) !== chart.sha256) throw Error('Chart checksum changed')
  sources([...chart.inputs, ...coast.inputs])
}

const harbor = json('data/world/riverfront.json')
const relief = readFileSync(join(root, 'data/world/tampa.tint'))
let wet = 0
for (let i = 0; i < relief.length; i += 2) if (relief[i] === 0) ++wet
if (relief.length !== harbor.grid.side ** 2 * 2 || harbor.input.colors.length !== 16 ||
    sha(relief) !== harbor.input.grid_sha || wet !== harbor.grid.wet_samples ||
    !['aerial', 'elevation'].every(key => harbor.input[key].startsWith('https://') && digest.test(harbor.input[key + '_sha']))) {
  throw Error('Tampa relief or source record changed. Recheck the urban survey.')
}

const manifest = json('theaters/florida/manifest.json')
const group = json('data/world/stream.json').theater
const survey = group.tiles.filter(row => !focused || row.theater === 'tampa-bay')
const keys = new Set(survey.map(row => row.id))
if (!keys.size || keys.size !== survey.length) throw Error('Missing or duplicate theater grid identity')
if (!focused && manifest.tiles.some(tile => tile.ring === 'theater' && !keys.has(tile.id))) {
  throw Error('Unlisted theater survey')
}
for (const row of survey) {
  const tile = manifest.tiles.find(t => t.id === row.id)
  if (!tile || tile.grid !== row.id || tile.ring !== 'theater' || tile.west !== row.west || tile.north !== row.north ||
      tile.step_m !== group.step_m || !tile.aerial || tile.cols !== tile.rows ||
      (tile.cols - 1) * tile.step_m !== group.edge_m) throw Error('Unexpected survey extent for ' + row.id)
}
const tiles = focused ? manifest.tiles.filter(tile => keys.has(tile.id)) : manifest.tiles
const inputs = new Set()
for (const [name, grid] of Object.entries(manifest.grids)) {
  if (focused && !keys.has(name)) continue
  if (!grid.inputs.length) throw Error('Empty input record ' + name)
  for (const file of grid.inputs) inputs.add(file)
}
const records = focused ? manifest.inputs.filter(item => inputs.has(item.file)) : manifest.inputs
sources(records)
for (const item of records) inputs.delete(item.file)
if (inputs.size) throw Error('Missing map sources ' + Array.from(inputs).join(', '))
if (!records.some(item => item.url === harbor.input.elevation && item.sha256 === harbor.input.elevation_sha)) {
  throw Error('The urban grid and Tampa tiles do not share a source elevation')
}

const names = new Set(readdirSync(here).filter(item => item.endsWith('.tile')))
let pointers = 0, total = 0, seams = 0
for (const tile of tiles) {
  const file = tile.id + '.tile'
  if (!names.delete(file) || !Object.hasOwn(manifest.grids, tile.grid)) throw Error('Unlisted or duplicate ' + file)
  const buf = readFileSync(join(here, file))
  const pointer = buf.length < 1024 && /^version https:\/\/git-lfs.github.com\/spec\/v1\r?\noid sha256:([0-9a-f]{64})\r?\nsize (\d+)\r?\n?$/u.exec(buf.toString())
  if ((pointer ? pointer[1] : sha(buf)) !== tile.sha256 || (pointer ? Number(pointer[2]) : buf.length) !== tile.bytes) {
    throw Error('Checksum or size mismatch for ' + file)
  }
  if (pointer) ++pointers
  total += tile.bytes
  if (!['east','west','north','south'].every(side => digest.test(tile.edges?.[side]))) throw Error('Missing border digests for ' + file)
  for (const other of tiles) {
    if (tile.ring !== other.ring) continue
    if (tile.north === other.north && tile.west + (tile.cols - 1)*tile.step_m === other.west) {
      if (tile.edges.east !== other.edges.west) throw Error('East border mismatch for ' + file)
      ++seams
    }
    if (tile.west === other.west && tile.north - (tile.rows - 1)*tile.step_m === other.north) {
      if (tile.edges.south !== other.edges.north) throw Error('South border mismatch for ' + file)
      ++seams
    }
  }
}
if ((!focused && names.size) || !seams) throw Error('Unexpected tiles or no shared borders')
if (focused) console.log('Tampa Bay surveys cover', Array.from(keys).join(', '), 'and', relief.length / 2, 'riverfront cells.')
console.log('Verified', tiles.length, 'tiles including', pointers, 'LFS pointers,', total, 'bytes and', seams, seams === 1 ? 'shared border.' : 'shared borders.')
console.log('Use pnpm map --help for the offline checks and artist rebuild instructions.')
