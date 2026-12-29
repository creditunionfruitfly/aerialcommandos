import { execFileSync } from 'node:child_process'
import { mkdtempSync, readFileSync, rmSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { join } from 'node:path'

export const base = 'd7ee6189762ca53216cab1b38fe67cad9411c189'
const fork = 'https://github.com/creditunionfruitfly/raysynapse.git'
const branch = 'refs/heads/aerialcommandos'
const git = (...args) => execFileSync('git', args, { encoding: 'utf8', timeout: 120000,
  env: { ...process.env, GIT_TERMINAL_PROMPT: '0' } }).trim()

export function validateLog(log, commits) {
  const entries = new Set(log.split(/\r?\n/).filter(line => line.startsWith('|')).map(line =>
    line.split('|').slice(1, -1).map(col => col.replaceAll('`', '').trim()))
    .filter(cells => cells.length >= 4 && cells.every(Boolean)).map(cells => cells[0]))
  for (const commit of commits) if (!entries.has(commit)) throw Error('Missing engine patch entry for ' + commit)
}

export function checkPatches() {
  const { renderer } = JSON.parse(readFileSync('raysynapse.json'))
  if (renderer.repository !== fork || !/^[a-f0-9]{40}$/.test(renderer.revision))
    throw Error('Use the declared fork and a full commit in raysynapse.json')
  const log = readFileSync('docs/engine/patches.md', 'utf8')
  // Compare the entire branch, including commits beyond the game's current pin.
  const repo = mkdtempSync(join(tmpdir(), 'aerial-patches-'))
  try {
    git('init', '--bare', '--quiet', repo)
    const run = (...args) => git('-C', repo, ...args)
    // The starter credits have relative links into the pinned tree. Keep
    // names and history in the same transfer, without downloading assets.
    run('fetch', '--quiet', '--no-tags', '--filter=blob:none', fork, branch)
    run('merge-base', '--is-ancestor', base, renderer.revision)
    run('merge-base', '--is-ancestor', renderer.revision, 'FETCH_HEAD')
    validateLog(log, run('rev-list', base + '..FETCH_HEAD').split('\n').filter(Boolean))
    const paths = run('ls-tree', '-rz', '--name-only', renderer.revision, '--', 'LICENSE', 'examples')
    return new Set(paths.split('\0').filter(Boolean))
  } finally {
    rmSync(repo, { recursive: true, force: true })
  }
}
