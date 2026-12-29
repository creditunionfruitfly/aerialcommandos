import { spawnSync } from 'node:child_process'
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs'
import { basename, resolve } from 'node:path'
import { strict as assert } from 'node:assert'
import { fileURLToPath } from 'node:url'

const root=fileURLToPath(new URL('../../',import.meta.url))
process.chdir(root)
const windows=process.platform==='win32'
const targets=windows?['windows','web']:['web']
const folder=resolve('builds','play',new Date().toISOString().replace(/[.:]/g,'-'))
mkdirSync(folder,{recursive:true})
function dev(name,...args) {
  const exe=windows?'./dev.cmd':'./dev'
  console.log([exe,...args].join(' '))
  const res=spawnSync(exe,[...args,'--json'],{shell:windows,encoding:'utf8',stdio:['ignore','pipe','inherit'],maxBuffer:64*1024*1024})
  if(res.error)throw res.error
  writeFileSync(resolve(folder,name+'.json'),res.stdout)
  const data=JSON.parse(res.stdout)
  assert.ok(data.ok&&res.status===0,JSON.stringify(data.problems))
  return data
}

const check=dev('check','check',windows?'--all':'--web')
for(const target of targets) {
  console.log(target,check.players[target].screenshot)
  const flights=['tests/flights/loofah.json','tests/flights/skyway.json']
  if(JSON.parse(readFileSync('data/flags.json')).defaults.campaign)flights.push('tests/replay/wet-feet.json')
  for(const flight of flights) {
    const id=basename(flight,'.json')
    const run=dev(target+'-'+id,'shot','--'+target,'--input',flight,'--timeout','2400')
    // A long CLI report elides inline snapshots. Read the full per-frame sidecars.
    const list=run.shots?.map(s=>({...s,game:s.game??JSON.parse(readFileSync(s.state)).game}))
    assert.ok(list?.length,id+' did not return screenshots')
    for(const shot of list) {
      const name=shot.name??shot.shot??basename(shot.screenshot,'.png')
      const image=shot.screenshot??shot.png
      console.log(name,image)
      assert.equal(shot.game?.guesses,0,'Camera discontinuity at '+name)
      assert.equal(shot.game?.misses,0,'Streaming failure at '+name)
      const master=resolve('tests','approved',target,id,name+'.png')
      if(existsSync(master))dev(target+'-'+id+'-'+name,'compare',master,image,'--out',resolve(folder,target+'-'+id+'-'+name+'.png'))
      else console.log('Pending visual approval',master)
    }
    if(id==='wet-feet')assert.equal(list.at(-1).game.result,1,'The mission did not complete')
  }
}
console.log('Playtest evidence',folder)
