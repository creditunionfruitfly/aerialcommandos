import { test } from 'node:test'
import { readFileSync } from 'node:fs'
import assert from 'node:assert/strict'
import { blocked } from '../tools/check.mjs'
import { checkRecord } from '../tools/provenance/assets.mjs'
import { validateLog } from '../tools/engine/patches.mjs'
import { ownersOf } from '../tools/roles.mjs'
import { checkLinks } from '../tools/links.mjs'
import { newest } from '../tools/site/versions.mjs'

test('Starter credit links must exist in the checked revision of the fork', () => {
  const credits = ['RAYSYNAPSE.md', 'fonts/OFL.txt']
  const files = new Set(['LICENSE','examples/first-words/sources.json',
    ...['first-words','sound-walk','physics-yard','toy-town'].map(name=>'examples/'+name+'/README.md')])
  checkLinks(credits, files)
  files.delete('examples/toy-town/README.md')
  assert.throws(() => checkLinks(credits, files), /toy-town.*pinned renderer/)
  assert.throws(() => checkLinks(credits), /fork check/)
  assert.throws(() => checkLinks(['RAYSYNAPSE.md'], files), /fonts\/OFL.txt/)
})

test('Getting started downloads the same player assets as the packaging jobs', () => {
  const imports = file => {
    const commands = readFileSync(file, 'utf8').split(/\r?\n/).map(row => row.trim())
      .filter(row => row.startsWith('git lfs pull --include'))
    assert.equal(commands.length, 1, file + ' needs one player import command')
    return commands[0]
  }
  assert.equal(imports('README.md'), imports('.github/actions/setup/action.yml'))
})

test('Pages restores the newest numbered patch of each milestone', () => {
  assert.deepEqual(newest([]), [])
  const releases = ['v0.0.2', 'v0.0.10', 'v0.0.9', 'v0.1.0', 'v0.1.1-rc', 'v1.0.0']
  assert.deepEqual(newest(releases), [
    { path: 'm0/', tag: 'v0.0.10', patch: 10 },
    { path: 'm1/', tag: 'v0.1.0', patch: 0 }
  ])
})

const base = { source: 'owner provided', tool: 'Suno', date: '2026-12-29', role: 'sound', license: 'generated-sound' }
test('owner-provided audio and Sound by OpenAI have different prompt requirements', () => {
  checkRecord(base, '')
  assert.throws(() => checkRecord({ ...base, tool: 'Sound by OpenAI' }, ''), /prompt/)
  checkRecord({ ...base, tool: 'Sound by OpenAI', prompt: 'Three dry shakes' }, '')
  assert.throws(() => checkRecord({ ...base, license: 'CC-BY-SA-4.0' }, ''), /license/)
  assert.throws(() => checkRecord({ ...base, date: '2025-02-30' }, ''), /date/)
})

test('CC BY needs both SimReady and the exact credit', () => {
  const asset = { ...base, license: 'CC-BY-4.0', source: 'NVIDIA SimReady', credit: 'Credit for the sample' }
  assert.throws(() => checkRecord(asset, 'Another credit'))
  assert.throws(() => checkRecord({ ...asset, source: 'Unknown' }, asset.credit))
  checkRecord(asset, asset.credit)
})

test('specific and shared paths override broad ownership', () => {
  assert.deepEqual(ownersOf('tools/art/export.mjs'), ['character'])
  assert.deepEqual(ownersOf('art/theaters/demo.blend'), ['world'])
  assert.deepEqual(ownersOf('main.cpp'), ['gameplay'])
  assert.deepEqual(ownersOf('src/world/sea.cpp'), ['world', 'rendering', 'gameplay'])
  assert.deepEqual(ownersOf('.github/workflows/ci.yml'), ['master', 'engine'])
})

test('an unlogged patch and an incomplete row are both rejected', () => {
  const hash = '1'.repeat(40)
  assert.throws(() => validateLog('', [hash]))
  assert.throws(() => validateLog('| ' + hash + ' | Shift | | Pending |', [hash]))
  validateLog('| ' + hash + ' | Shift | Both players | Pending |', [hash])
})

test('punctuation and case cannot hide a blocked phrase in a filename', () => {
  assert.ok(blocked('dir/Fake_Title.ogg', ['fake title']))
  assert.equal(blocked('shell', ['hell']), undefined)
})
