import { execFileSync } from 'node:child_process'
import { existsSync, readFileSync } from 'node:fs'
import { checkAssets } from './provenance/assets.mjs'
import { checkPatches } from './engine/patches.mjs'
import { template, templatePath } from './roles.mjs'
import { checkLinks } from './links.mjs'

const read = file => readFileSync(file, 'utf8')
const files = () => execFileSync('git', ['ls-files', '--cached', '--others', '--exclude-standard', '-z'],
  { encoding: 'utf8' }).split('\0').filter(file => file && existsSync(file))

export function checkJson(names) {
  for (const file of names.filter(f => f.endsWith('.json'))) {
    let value
    try { value = JSON.parse(read(file)) } catch (error) { throw Error(file + ' — ' + error.message) }
    if (file.startsWith('data/') && (typeof value?._source !== 'string' || !value._source.trim()))
      throw Error('Missing _source in ' + file)
  }
}

export function blocked(text, terms) {
  const normalize = value => value.normalize('NFKD').toLowerCase().replace(/\p{M}/gu, '')
    .replace(/[^\p{L}\d]+/gu, ' ').trim()
  const words = ' ' + normalize(text) + ' '
  return terms.find(term => words.includes(' ' + normalize(term) + ' '))
}

export function checkContent(names) {
  const { terms } = JSON.parse(read('data/blocked-words.json'))
  if (!Array.isArray(terms) || !terms.length || terms.some(term => typeof term !== 'string' || !term.trim()))
    throw Error('Invalid blocked terms')
  const screen = (file, text) => {
    const term = blocked(text, terms)
    if (term) throw Error(file + ' contains blocked wording “' + term + '”')
  }
  function visit(file, value) {
    if (typeof value === 'string') screen(file, value)
    else if (value && typeof value === 'object')
      for (const [key, child] of Object.entries(value)) if (key !== '_source') visit(file, child)
  }
  for (const file of names) {
    screen(file, file)
    if (/^(?:data\/(?:campaign|gags|strings|missions\/.+|captions\/.+)|game)\.json$/.test(file)) visit(file, JSON.parse(read(file)))
    else if (/\.(?:vtt|srt|sbv)$/i.test(file) || /^data\/missions\/.+\.(?:txt|md|ya?ml)$/.test(file)) screen(file, read(file))
  }
}

if (import.meta.main) {
  const names = files()
  let rendererFiles
  const checks = [
    ['JSON and data sources', () => checkJson(names)],
    ['Provenance and licenses', () => checkAssets(names)],
    ['Fork patch log', () => { rendererFiles = checkPatches() }],
    ['Markdown files and anchors', () => checkLinks(names, rendererFiles)],
    ['Product text and filenames', () => checkContent(names)],
    ['Role sign-offs', () => {
      if (read(templatePath).replaceAll('\r\n', '\n') !== template()) throw Error('Run pnpm pr:template and commit the result')
    }]
  ]
  for (const [label, run] of checks) {
    try { await run(); console.log('PASS', label) }
    catch (error) { console.error('FAIL', label, error.message); process.exitCode = 1 }
  }
}
