import { execFileSync } from 'node:child_process'
import { cpSync, existsSync, mkdtempSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { join, resolve } from 'node:path'
import { packager } from '@electron/packager'
import { icon as drawIcon } from './icon.mjs'

if (process.platform !== 'darwin') throw Error('Run the Mac packaging step on macOS')
const milestone = process.argv[2] ?? 'local'
if (!/^(?:local|M[0-9]+(?:-[a-z0-9-]+)?)$/.test(milestone)) throw Error('Use a milestone name such as M1')
if (!existsSync('dist/web/game.wasm')) throw Error('Package the pinned web player first')
const name = 'Capy Aerial Commandos'
const commit = execFileSync('git', ['rev-parse','HEAD'], { encoding: 'utf8' }).trim()
// version.json and the pilot's HUD identify the same binary even when
// another commit lands during a long package run.
if (!readFileSync('dist/web/game.wasm').includes(commit))
  throw Error('The web package predates this commit. Run ./dev package --web --pinned before packaging the app.')
const work = mkdtempSync(join(tmpdir(), 'capy-mac-'))
const dir = join(work, 'player')
mkdirSync(dir)
const iconset = join(work, 'Capy.iconset')
mkdirSync(iconset)
// Render the fur and whiskers once at the largest Retina size. Sampling
// the embedded portrait directly at 16 or 32 px leaves isolated bright pixels.
const portrait = join(work, 'portrait.png')
writeFileSync(portrait, drawIcon(1024))
const sizes = new Map([[1024, portrait]])
for (const size of [16,32,128,256,512]) for (const scale of [1,2]) {
  const pixels = size * scale
  const file = join(iconset, 'icon_' + size + 'x' + size + (scale === 2 ? '@2x' : '') + '.png')
  if (sizes.has(pixels)) cpSync(sizes.get(pixels), file)
  else {
    execFileSync('sips', ['--resampleHeightWidth', String(pixels), String(pixels), portrait, '--out', file])
    sizes.set(pixels, file)
  }
}
const icon = join(work, 'Capy.icns')
execFileSync('iconutil', ['-c','icns',iconset,'-o',icon])
const version = '0.' + (milestone.match(/^M(\d+)/)?.[1] ?? 0) + '.0'
writeFileSync(join(dir, 'package.json'), JSON.stringify({
  name: 'aerialcommandos', productName: name, main: 'main.cjs', version, description: 'Capy Aerial Commandos playtest'
}))
cpSync('tools/mac/main.cjs', join(dir, 'main.cjs'))
cpSync('tools/mac/range.cjs', join(dir, 'range.cjs'))
cpSync('dist/web', join(dir, 'web'), { recursive: true })
writeFileSync(join(dir, 'web/version.json'), JSON.stringify({commit, milestone, tag:null, time:new Date().toISOString()}))
const [folder] = await packager({
  dir, name, icon, arch: process.arch, platform:'darwin', appBundleId:'com.creditunionfruitfly.aerialcommandos',
  appVersion: version, buildVersion: version, electronVersion:'45.8.2', prune:false, asar:false,
  out:join(work,'built'), overwrite:false, osxSign:false
})
const target = resolve('builds',milestone)
mkdirSync(target,{recursive:true})
const bundle = join(target,name + '.app')
if (existsSync(bundle)) throw Error('Keep this build or move it aside before reusing ' + bundle)
execFileSync('ditto', [join(folder,name+'.app'),bundle])
execFileSync('codesign', ['--force','--deep','--sign','-',bundle], {stdio:'inherit'})
execFileSync('codesign', ['--verify','--deep','--strict',bundle])
rmSync(work, {recursive:true})
console.log(bundle)
