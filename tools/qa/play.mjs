import { spawnSync } from 'node:child_process'
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs'
import { basename, join, resolve } from 'node:path'
import { strict as assert } from 'node:assert'
import { checkPhoto } from './photo.mjs'
import { fileURLToPath } from 'node:url'

const root=fileURLToPath(new URL('../../',import.meta.url))
process.chdir(root)
const windows=process.platform==='win32'
const targets=windows?['windows','web']:['web']
// Explicit output directories keep the early frames after the engine prunes auto-runs.
const folder=join('builds','play',new Date().toISOString().replace(/[.:]/g,'-'))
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

const check=dev('check','check',windows?'--all':'--web','--out',join(folder,'check'))
for(const target of targets) {
  console.log(target,check.players[target].screenshot)
  const flights=['tests/flights/loofah.json','tests/flights/shoulder.json','tests/flights/skyway.json']
  const flags=JSON.parse(readFileSync('data/flags.json')).defaults
  if(flags.photo&&flags.path_tracing)flights.push('tests/flights/photo.json')
  if(flags.campaign)flights.push(
    'tests/flights/opening.json','tests/flights/briefing.json','tests/flights/briefing-skip.json',
    'tests/flights/vitamins.json','tests/flights/retry.json','tests/flights/wakes.json','tests/replay/wet-feet.json')
  if(flags.act_one)for(const number of [2,3,4,5])flights.push('tests/replay/mission-0'+number+'.json')
  if(flags.act_one&&flags.peel_route)flights.push('tests/flights/sonar-contact.json')
  if(flags.act_one&&flags.needle_route&&process.argv.includes('--approaches'))
    flights.push('tests/flights/display-high.json','tests/flights/display-low.json')
  for(const flight of flights) {
    const id=basename(flight,'.json')
    const run=dev(target+'-'+id,'shot','--'+target,'--input',flight,'--out',join(folder,target+'-'+id),'--timeout','2400')
    // A long CLI report elides inline snapshots. Read the full per-frame sidecars.
    const list=run.shots?.map(s=>({...s,game:s.state?JSON.parse(readFileSync(s.state)).game:s.game}))
    assert.ok(list?.length,id+' did not return screenshots')
    for(const shot of list) {
      const name=shot.name??shot.shot??basename(shot.screenshot,'.png')
      const image=shot.screenshot??shot.png
      console.log(name,image)
      assert.equal(shot.game?.viewReady,true,'Captured before rendering was ready at '+id+'/'+name)
      assert.equal(shot.game?.guesses,0,'Camera discontinuity at '+name)
      assert.equal(shot.game?.misses,0,'Streaming failure at '+name)
      const master=resolve('tests','approved',target,id,name+'.png')
      if(existsSync(master))dev(target+'-'+id+'-'+name,'compare',master,image,'--out',resolve(folder,target+'-'+id+'-'+name+'.png'))
      else console.log('Pending visual approval',master)
    }
    const moments=Object.fromEntries(list.map(s=>[s.name,s.game]))
    if(id==='sonar-contact') {
      for(const {game} of list)assert.ok(game.mission===5&&game.routeGuide&&game.safe)
      assert.equal(moments.crest.guidePrompt,'FOLLOW PING')
      assert.equal(moments.track.guidePrompt,'SCANNING')
    }
    if(id==='display-high'||id==='display-low') {
      for(const {game} of list)assert.ok(game.mission===4&&game.routeGuide&&game.safe)
      for(const point of ['satsuma','formation'])assert.equal(moments[point].highRoute,id==='display-high')
    }
    if(id==='loofah')assert.equal(moments.level.visibleTankers,0)
    if(['briefing','briefing-skip','wakes','retry','wet-feet'].includes(id)) {
      for(const {game,name} of list)assert.equal(game.visibleTankers,1,'Juice Box at '+id+'/'+name)
    }
    if(id==='photo')checkPhoto(moments,target)
    if(id==='skyway') {
      const map=JSON.parse(readFileSync('data/pois.json'))
      const limit=JSON.parse(readFileSync('data/measurement.json')).route_tolerance_m
      const home=map.theaters.find(t=>t.id==='fort-loofah').center
      const bridge=map.pois.find(p=>p.id==='sunshine-skyway')
      for(const [name,point] of [['skyway',bridge],['loofah',home]]) {
        const {position:[x,,z],range,acceptedTile}=moments[name]
        const offset=Math.hypot(x-(point.east_m-home.east_m),z+(point.north_m-home.north_m))
        console.log(name,offset.toFixed(1)+' m from pin, last accepted tile',acceptedTile)
        assert.equal(range,false)
        assert.ok(offset<=limit,'Missed '+name+' by '+offset.toFixed(1)+' m')
        assert.ok(acceptedTile,'Missing verified grid at '+name)
      }
      assert.ok(moments.loofah.tileRevision>moments.skyway.tileRevision,'No tiles accepted on return leg')
    }
    if(id==='shoulder') {
      for(const name of ['shoulder','return','jaw','clear','bank']) assert.match(moments[name].camera,/Cockpit/)
      for(const name of ['before','chin','after','portrait']) assert.match(moments[name].camera,/Pilot/)
      assert.match(moments.chase.camera,/Chase/)
      for(const [a,b,c] of [['before','chin','after'],['return','jaw','clear']]) {
        assert.equal(moments[a].ticks+1,moments[b].ticks)
        assert.equal(moments[b].ticks+1,moments[c].ticks)
      }
    }
    if(id==='opening') {
      const names=JSON.parse(readFileSync('data/art/opening-tracks.json')).shots.map(s=>s.name)
      assert.deepEqual([...new Set(list.filter(s=>s.game.mode==='opening').map(s=>s.game.scene))],names)
      assert.match(moments.order.caption,/Bath time/i)
      assert.match(moments.minutes.caption,/Five more minutes/i)
      assert.equal(moments.exit.mode,'easy')
    }
    if(id==='briefing') {
      assert.equal(moments.steps.scene,'B01_Step')
      assert.equal(moments.steps.viewReady,true)
      assert.equal(moments.answer.caption,"Yuzu: Can't, man. No.")
      assert.equal(moments.questioned.cheeks,1)
      assert.equal(moments.answer.cheeks,1)
      assert.equal(moments.salute.scene,'B03_Name')
      assert.equal(moments.runway.mode,'easy')
      // Marmalade adds a smaller span than Tangent and the Juice Box.
      // The distant reserve pool stays out of both poses.
      if(moments.runway.aircraft==='Tangent')for(const shot of ['steps','answer','salute']) {
        const flight=moments.runway.poseSpanBytes
        const colonel=moments[shot].poseSpanBytes-flight
        assert.ok(colonel>0&&colonel<flight,'Unexpected pose range at '+shot)
      }
    }
    if(id==='briefing-skip') {
      assert.equal(moments.short.mode,'briefing')
      assert.equal(moments.skipped.mode,'easy')
    }
    if(id==='wakes') {
      assert.equal(moments.range.range,true)
      const side=JSON.parse(readFileSync('data/sea/geography.json')).map.wake_pixels
      // Passing bytes as texels would put the final row beyond the whole RGBA8 map.
      assert.ok((moments.clear.wakeRows-1)*4>=side,'The flight did not stress the wake row stride')
      assert.equal(moments.clear.result,0)
      assert.ok(moments.clear.ticks>moments.across.ticks)
    }
    if(id==='wet-feet') {
      assert.ok(moments.runway.grounded&&moments.runway.speed_mps>0)
      assert.equal(moments.debrief.result,1,'The mission did not complete')
      assert.equal(moments.debrief.pops,3)
      assert.equal(moments.debrief.medals,3)
      assert.ok(moments.carrots.fruit>0 && moments.twins.hulls===3)
    }
    if(/^mission-0[2-5]$/.test(id)) {
      const chapter=Number(id.at(-1))
      const end=moments.debrief
      assert.equal(end.mission,chapter,id)
      assert.equal(end.result,1,id+' did not complete')
      assert.equal(end.page,'debrief',id+' did not return from replay')
      assert.equal(end.medals,3,id+' lost the clean run')
      assert.equal(end.hits,chapter===4?0:chapter===5?5:4,id)
      for(const {game} of list) {
        assert.equal(game.regionalSoundFailures,0)
        assert.equal(game.fleetFailed,0)
      }
      if(chapter!==3)assert.ok(end.fleetLoaded>0,'No regional rig loaded')
      if(chapter===4) {
        for(const {game} of list)assert.ok(game.safe)
        assert.match(moments.level.advice,/Hold this height/)
        assert.match(moments.girder.advice,/Hold this height/)
        const bridge=JSON.parse(readFileSync('data/pois.json')).pois.find(p=>p.id==='sunshine-skyway')
        assert.ok(moments.under.position[1]<bridge.facts.clearance_m,'Expected to fly under the main span')
      }
      if(chapter===5) {
        assert.ok(moments.sonar.safe&&moments.rearm.safe)
        assert.ok(moments.rising.reveal<moments.rind.reveal)
        assert.ok(moments.bottle.wholeBottle&&moments.pour.wholeBottle)
        assert.ok(moments.pour.bottleFill<moments.bottle.bottleFill)
        assert.ok(moments.cheeks.cheeks>0)
        assert.ok(moments.eyes.eyes>0)
        assert.ok(!moments.peel.wholeBottle)
      }
    }
    if(id==='vitamins') {
      assert.ok(!moments.rattle.bottle&&moments.rattle.bottleSeconds<0)
      assert.match(moments.rattle.caption,/rattles/)
      assert.match(moments.pour.caption,/Satsuma.*vitamins/)
      assert.ok(moments.gulp.bottle&&!moments.stowed.bottle)
    }
    if(id==='retry') {
      assert.equal(moments['off-course'].result,2)
      assert.equal(moments.retry.result,0)
      assert.equal(moments.retry.beat,moments['on-course'].beat)
    }
  }
}
console.log('Playtest evidence',resolve(folder))
