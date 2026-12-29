import { execFileSync } from 'node:child_process'
import { existsSync, readFileSync, readdirSync, statSync, writeFileSync } from 'node:fs'
import { join } from 'node:path'
import { hosting } from './serve.mjs'

const root = 'dist/web'
const run = (program, ...args) => execFileSync(program, args, { encoding: 'utf8' }).trim()
const write = (name, data) => writeFileSync(join(root, name), JSON.stringify(data, null, 2) + '\n')
const milestone = /^v0\.(\d+)\.(\d+)$/

export function newest(tags) {
  const selected = new Map()
  for (const tag of tags) {
    const match = milestone.exec(tag)
    if (!match) continue
    const path = 'm' + match[1] + '/'
    const patch = Number(match[2])
    if (!selected.has(path) || patch > selected.get(path).patch) selected.set(path, { path, tag, patch })
  }
  return [...selected.values()]
}

function restore({ path, tag }) {
  const archive = 'AerialCommandos-web-' + tag + '.zip'
  run('gh', 'release', 'download', tag, '--pattern', archive, '--dir', 'dist', '--clobber')
  const folder = join(root, path)
  run('unzip', '-q', join('dist', archive), '-d', folder)
  const version = JSON.parse(readFileSync(join(folder, 'version.json')))
  if (version.tag !== tag || !/^[a-f0-9]{40}$/.test(version.commit) ||
      !Date.parse(version.time) || !existsSync(join(folder, 'index.html'))) throw Error('Invalid build for ' + tag)
  return { ...version, path }
}

if (import.meta.main) {
  const tag = process.argv[2] === '--pages' ? null : process.argv[2]
  if (tag !== null && !milestone.test(tag)) throw Error('Expected --pages or a milestone tag')
  const version = { commit: run('git', 'rev-parse', 'HEAD'), tag, time: new Date().toISOString() }
  write('version.json', version)
  if (tag === null) {
    const tags = run('gh', 'api', '--paginate', 'repos/{owner}/{repo}/releases', '--jq',
      '.[] | select(.draft == false) | .tag_name').split(/\r?\n/)
    write('builds.json', [{ ...version, path: './' }, ...newest(tags).map(restore)])
    const bytes = readdirSync(root, { recursive: true, withFileTypes: true })
      .filter(file => file.isFile()).reduce((n, file) => n + statSync(join(file.parentPath, file.name)).size, 0)
    const megabytes = bytes / 1e6
    const size = 'Pages site is ' + megabytes.toFixed(2) + ' MB'
    console.log(megabytes >= hosting.warn_mb ? '::warning::' + size : size)
  }
}
