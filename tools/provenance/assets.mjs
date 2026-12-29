import { readFileSync, statSync } from 'node:fs'
import { parse } from 'yaml'
import { ownership } from '../roles.mjs'

const licenses = new Set(['original', 'CC0-1.0', 'US-public-data', 'CC-BY-4.0', 'generated-image', 'generated-sound', 'OFL-1.1'])
const present = value => typeof value === 'string' && value.trim() !== ''

export function checkRecord(record, credits) {
  for (const field of ['source', 'tool', 'date', 'license', 'role'])
    if (!present(record?.[field])) throw Error('Missing ' + field)
  const { source, tool, date, license, role, prompt, credit } = record
  if (!/^\d{4}-\d{2}-\d{2}$/.test(date) || !Number.isFinite(Date.parse(date)) ||
      new Date(date).toISOString().slice(0, 10) !== date) throw Error('Invalid date ' + date)
  if (!Object.hasOwn(ownership.roles, role)) throw Error('Unknown role ' + role)
  if (!licenses.has(license)) throw Error('Unapproved license ' + license)
  if (license === 'CC-BY-4.0' && (!/NVIDIA SimReady/i.test(source) || !present(credit) ||
      !credits.split(/\r?\n/).some(line => line.trim() === credit.trim())))
    throw Error('CC-BY-4.0 needs an NVIDIA SimReady source and its full credit line in CREDITS.md')
  // The owner supplies externally generated assets without prompts. Keep the Sound by OpenAI log.
  if (license === 'generated-sound' && /openai|chatgpt|audiogen|^sound$/i.test(tool) && !present(prompt))
    throw Error('Missing Sound by OpenAI prompt')
}

export function checkAssets(files) {
  const names = new Set(files)
  const credits = readFileSync('CREDITS.md', 'utf8')
  const suffix = '.prov.yaml'
  for (const file of names) {
    if (file.endsWith(suffix)) {
      if (!names.has(file.slice(0, -suffix.length))) throw Error('Orphan sidecar ' + file)
      try { checkRecord(parse(readFileSync(file, 'utf8')), credits) }
      catch (error) { throw Error(file + ' — ' + error.message) }
    } else if (/^(art|audio|film|theaters|models|levels|sounds)\//.test(file) ||
               /^fonts\/.*\.(ttf|otf)$/i.test(file) || /^data\/.*\.(m4a|wav|ogg|mp3)$/i.test(file)) {
      if (file.endsWith('/.gitkeep') && statSync(file).size === 0) continue
      if (!names.has(file + suffix)) throw Error('Missing ' + file + suffix)
    }
  }
}
