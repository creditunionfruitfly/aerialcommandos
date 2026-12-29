// Fast offline validation for contributors and CI. Rebuilds are explicit.
import { createHash } from 'node:crypto'
import { readFileSync, readdirSync } from 'node:fs'
import { dirname, join, resolve } from 'node:path'
import { fileURLToPath } from 'node:url'
import { spawnSync } from 'node:child_process'

const root = resolve(dirname(fileURLToPath(import.meta.url)), '../..')
const here = join(root, 'theaters/florida')
const args = process.argv.slice(2)
const help = [
  'pnpm map                         Verify committed grids or Git LFS pointers, offline',
  'pnpm map --rebuild               Bake from the cached public sources, fetching missing inputs',
  'pnpm map --rebuild --chart       Also regenerate the cockpit chart and coastal mask',
  'python tools/map/eola.py --rebuild   Recheck the raw lake sources and regenerate the city tints',
  'python tools/map/harbor.py --rebuild   Recheck the river shoreline and Tampa ground',
  'For a rebake use Python 3.12 with python -m pip install -r tools/map/requirements.txt.',
  'Activate that environment first, or set PYTHON to its interpreter. Raw rasters stay in art/map/raw/.'
].join('\n')
if (args.includes('--help')) {
  console.log(help)
  process.exit(0)
}
if (args.some(arg => !['--rebuild', '--chart'].includes(arg)) || (args.includes('--chart') && !args.includes('--rebuild'))) {
  throw Error(help)
}
if (args.includes('--rebuild')) {
  const python = process.env.PYTHON || (process.platform === 'win32' ? 'python' : 'python3')
  const result = spawnSync(python, ['-B', 'tools/map/tiles.py', ...args.filter(a => a === '--chart')],
                           { stdio: 'inherit', cwd: root })
  if (result.error || result.status !== 0) throw Error('Map bake failed. ' + help)
  if (args.includes('--chart')) {
    const coast = spawnSync(python, ['-B', 'tools/map/coast.py'], { stdio: 'inherit', cwd: root })
    if (coast.error || coast.status !== 0) throw Error('Coast bake failed. ' + help)
    const tables = spawnSync(process.execPath, ['tools/sea/build.mjs'], { stdio: 'inherit', cwd: root })
    if (tables.error || tables.status !== 0) throw Error('Sea tables failed.')
  }
}

const waves = spawnSync(process.execPath, ['tools/sea/build.mjs', '--check'], { stdio: 'inherit', cwd: root })
if (waves.error || waves.status !== 0) throw Error('Sea wave tables need to be regenerated')
const sha = bytes => createHash('sha256').update(bytes).digest('hex')
const json = path => JSON.parse(readFileSync(path, 'utf8'))
const manifest = json(join(here, 'manifest.json'))
const chart = json(join(root, 'data/world/chart.sources.json'))
const coast = json(join(root, 'data/sea/coast.sources.json'))
const geography = json(join(root, 'data/sea/geography.json'))
if (sha(readFileSync(join(root, 'data/sea/coast.rle'))) !== coast.sha256 ||
    coast.max_error_deg.some(error => error > geography.map.max_error_deg)) throw Error('Coastal mask or projection changed')
const town = json(join(root, 'data/world/lakefront.json')).cover
const urban = readFileSync(join(root, 'data/world/orlando.tint'))
if (urban.length * 2 !== town.side ** 2 || town.palette.rgb.length !== 16 || sha(urban) !== town.digest) {
  throw Error('Orlando tint classes changed. Recheck the lake sources.')
}
const harbor = json(join(root, 'data/world/riverfront.json'))
const relief = readFileSync(join(root, 'data/world/tampa.tint'))
if (relief.length !== harbor.grid.side ** 2 * 2 || harbor.input.colors.length !== 16 ||
    sha(relief) !== harbor.input.grid_sha ||
    !['aerial', 'elevation'].every(key => harbor.input[key].startsWith('https://') &&
      /^[0-9a-f]{64}$/.test(harbor.input[key + '_sha']))) {
  throw Error('Tampa relief or source record changed. Recheck the urban survey.')
}
const inputs = new Set(manifest.inputs.map(item => item.file))
if (sha(readFileSync(join(root, 'data/world/chart.rle'))) !== chart.sha256) throw Error('Chart checksum changed')
for (const item of [...manifest.inputs, ...chart.inputs, ...coast.inputs]) {
  if (!/^[0-9a-f]{64}$/.test(item.sha256) || !item.url.startsWith('https://')) throw Error('Invalid source ' + item.file)
}
for (const [name, grid] of Object.entries(manifest.grids)) {
  if (!grid.inputs.length || grid.inputs.some(item => !inputs.has(item))) throw Error('Incomplete input record ' + name)
}
const names = new Set(readdirSync(here).filter(item => item.endsWith('.tile')))
let pointers = 0, total = 0, seams = 0
for (const tile of manifest.tiles) {
  const file = tile.id + '.tile'
  if (!names.delete(file) || !Object.hasOwn(manifest.grids, tile.grid)) throw Error('Unlisted or duplicate ' + file)
  const buf = readFileSync(join(here, file))
  const pointer = buf.length < 1024 && /^version https:\/\/git-lfs.github.com\/spec\/v1\r?\noid sha256:([0-9a-f]{64})\r?\nsize (\d+)\r?\n?$/u.exec(buf.toString())
  if ((pointer ? pointer[1] : sha(buf)) !== tile.sha256 || (pointer ? Number(pointer[2]) : buf.length) !== tile.bytes) {
    throw Error('Checksum or size mismatch for ' + file)
  }
  if (pointer) ++pointers
  total += tile.bytes
  if (!tile.edges || !Object.values(tile.edges).every(code => /^[a-f0-9]{64}$/u.test(code))) throw Error('Missing border digests for ' + file)
  for (const other of manifest.tiles) {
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
if (names.size || !seams) throw Error('Unexpected tiles or no shared borders')
console.log('Verified', manifest.tiles.length, 'tiles including', pointers, 'LFS pointers,', total, 'bytes and', seams, 'shared borders.')
console.log('Use pnpm map --help for the offline checks and artist rebuild instructions.')
