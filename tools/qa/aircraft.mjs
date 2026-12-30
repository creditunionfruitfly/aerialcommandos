// Exercise the actual menu, save store and imported aircraft in one disposable profile.
import assert from 'node:assert/strict'
import {mkdtempSync,readFileSync,rmSync} from 'node:fs'
import {tmpdir} from 'node:os'
import {resolve,join} from 'node:path'
import {chromium,_electron} from 'playwright'
import {serve} from '../site/serve.mjs'
import {aircraft,controls,testWindow} from './scenario.mjs'
import {campaignEvents,movieSize} from './interruptions.mjs'

const target=process.argv[2]
const mac=target&&!target.startsWith('http')
const folder=process.env.EVIDENCE_DIR??'builds/qa/aircraft'
const stock=JSON.parse(readFileSync('data/weapons.json'))
const title='Capy Aerial Commandos'
const local=target?null:await serve()
const profile=mkdtempSync(join(tmpdir(),'capy-planes-'))
let client
try {
  const contents=mac?resolve('builds',target,title+'.app/Contents'):undefined
  const executablePath=mac?join(contents,'MacOS',title):undefined
  client=mac?await _electron.launch({executablePath,args:['--user-data-dir='+profile,'--mute-audio']}):
    await chromium.launch({channel:'chromium'})
  const page=mac?await testWindow(client):await client.newPage({viewport:{width:1280,height:720}})
  const bytes=mac?movieSize(join(contents,'Resources/app/web/bath-times-over.mp4')):movieSize()
  const {errors,skipMovie}=campaignEvents(page,bytes,mac?undefined:target??local.url)
  const {ready,frames,select,chooseAircraft,key,state,shot}=controls(page,folder)
  if(!mac)await page.goto(target??local.url)
  const wait=async (what,ok)=>{
    const until=Date.now()+90000
    while(Date.now()<until) {
      const s=await state()
      if(ok(s))return s
    }
    await shot('stalled')
    assert.fail(what)
  }
  const home=async()=>{
    await key('Escape')
    await select('Return to title')
    await wait('title',s=>s.page==='title')
  }
  const active=async name=>{
    const s=await wait('visible '+name,s=>s.mode==='easy'&&s.viewReady)
    assert.equal(s.aircraft,name)
    assert.equal(s.visibleAircraft,1)
    assert.equal(s.guesses,0)
    assert.equal(s.misses,0)
    return s
  }
  const skip=async mode=>{
    await page.keyboard.down('q')
    try{await wait('skip '+mode,s=>s.mode!==mode)}
    finally{await page.keyboard.up('q')}
    await frames(3)
  }
  await ready()
  await wait('logbook',s=>s.logbook)
  for(const [name,id] of aircraft) {
    await select('Practice Range')
    await chooseAircraft(name)
    await shot(id+'-menu')
    await select('Begin practice')
    const s=await active(name)
    assert.equal(s.mountedOranges,stock.orange.carried[id])
    assert.equal(s.mountedMissiles,stock.missile.carried)
    await wait('lock on the first balloon',f=>f.lock>=1)
    await key('v')
    await key('g')
    const release=await shot(id+'-release')
    assert.equal(release.mountedOranges,s.mountedOranges-1)
    assert.equal(release.mountedMissiles,s.mountedMissiles-1)
    assert.equal(release.mountedOranges,release.oranges)
    assert.equal(release.mountedMissiles,release.missiles)
    await home()
    await select('Free Flight')
    await select('Take off')
    const runway=await active(name)
    assert.ok(runway.grounded)
    assert.equal(runway.mountedOranges+runway.mountedMissiles,0)
    await shot(id+'-wheels')
    await home()
    await select('Free Flight')
    await select('Air start')
    await active(name)
    for(const view of ['Chase','Cockpit','Pilot']) {
      if(view!=='Chase')await key('z')
      await frames(30)
      const f=await shot(id+'-'+view.toLowerCase())
      assert.ok(f.camera.startsWith(view))
      assert.equal(f.aircraft,name)
      assert.equal(f.visibleAircraft,1)
      assert.equal(f.guesses,0)
    }
    await home()
  }
  // The last free flight used the interceptor. Start a campaign in the strike
  // aircraft, then select a third plane without overwriting either save.
  await select('Campaign')
  await chooseAircraft('Pulp Wagon')
  await select('New Campaign')
  if((await state()).mode==='opening')await skipMovie('aircraft campaign skip',()=>skip('opening'))
  await wait('boarding',s=>s.mode==='briefing')
  await skip('briefing')
  assert.ok((await active('Pulp Wagon')).campaign)
  await home()
  await select('Practice Range')
  await chooseAircraft('Tangent')
  await key('Escape')
  await frames(30)
  await page.reload()
  await ready()
  const saved=await wait('two saves',s=>s.logbook&&s.savedCampaign&&s.bookmark)
  assert.equal(saved.selectedAircraft,'Tangent')
  await select('Campaign')
  await select('Continue')
  assert.ok((await active('Pulp Wagon')).campaign)
  await home()
  await select('Free Flight')
  await select('Resume flight')
  await active('Zephyr Peel')
  await key('m')
  await key('ArrowRight')
  await select('Fly from here')
  const moved=await active('Zephyr Peel')
  assert.ok(moved.destination>0)
  await shot('interceptor-relocated')
  await home()
  assert.deepEqual(errors,[])
  console.log('All three aircraft, loadouts, camera positions, independent saves and a chart jump passed')
} finally {
  await client?.close()
  local?.server.close()
  rmSync(profile,{recursive:true,force:true})
}
