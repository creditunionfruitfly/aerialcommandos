// Drive the installed game with ordinary keys, in a separate empty pilot profile.
import {strict as assert} from 'node:assert'
import {existsSync,mkdtempSync,rmSync} from 'node:fs'
import {resolve,join} from 'node:path'
import {tmpdir} from 'node:os'
import {_electron} from 'playwright'
import {controls,events} from '../qa/scenario.mjs'

const milestone=process.argv[2]??'M2'
const title='Capy Aerial Commandos'
const contents=resolve('builds',milestone,title+'.app/Contents')
const executablePath=join(contents,'MacOS',title)
const film=existsSync(join(contents,'Resources/app/web/bath-times-over.mp4'))
const folder=process.env.EVIDENCE_DIR??resolve('builds',milestone,'campaign')
const profile=mkdtempSync(join(tmpdir(),'capy-campaign-'))
const app=await _electron.launch({executablePath,args:['--user-data-dir='+profile],timeout:90000})
try {
  const page=await app.firstWindow()
  const errors=events(page)
  const {state,key,shot,ready,frames,select}=controls(page,folder)
  async function wait(reason,condition,timeout=45000) {
    const end=Date.now()+timeout
    let s
    do {
      s=await state()
      if(condition(s))return s
    }while(Date.now()<end)
    console.log('Stopped at',s.mode,s.page,s.scene,s.sceneSeconds,s.selected,s.target,s.lock)
    await shot('timeout')
    assert.fail(reason)
  }
  const skip=async mode=>{
    await page.keyboard.down('q')
    try {await wait('skip '+mode,s=>s.mode!==mode)}
    finally {await page.keyboard.up('q')}
    await frames(2)
  }
  const home=async()=>{
    await key('Escape')
    await select('Return to title')
    await wait('title after flight',s=>s.page==='title')
  }
  const airborne=async()=>wait('flyable scene',s=>s.mode==='easy'&&s.viewReady)
  const heard=(s,name)=>s.sound.voices.some(v=>v.heard&&v.sound===name)
  await ready()
  const first=await wait('logbook and title music',s=>s.logbook&&heard(s,'title'))
  assert.equal(first.savedCampaign,false)
  await shot('title')
  await select('Campaign')
  await select('New Campaign')
  await wait('movie clock',s=>s.mode==='opening'&&s.sceneSeconds>1)
  const intro=await shot('intro')
  assert.equal(intro.movie,film)
  if(!film)assert.ok(heard(intro,'film/bath_times_over'))
  await key('q')
  assert.equal((await state()).mode,'opening')
  await skip('opening')
  for(const [sec,name] of [[.5,'steps'],[4,'bottle'],[5.65,'call-sign'],[6.55,'answer'],[9,'salute']]){
    await wait('briefing '+name,s=>s.mode==='briefing'&&s.sceneSeconds>=sec)
    const scene=await shot(name)
    assert.equal(scene.mode,'briefing')
    assert.equal(scene.guesses,0)
  }
  assert.ok((await airborne()).campaign)
  assert.ok((await shot('runway')).grounded)
  await home()
  await wait('campaign save',s=>s.savedCampaign)
  await frames(24)
  await page.reload()
  await ready()
  await wait('campaign reload',s=>s.logbook&&s.savedCampaign)
  await select('Campaign')
  await select('Continue')
  assert.ok((await airborne()).campaign)
  await shot('continued')
  await home()
  await select('Practice Range')
  await select('Begin practice')
  assert.ok((await airborne()).range)
  await wait('first missile lock',s=>s.lock>=1)
  const fresh=await shot('lock')
  await key('v')
  await key('f')
  await key('g')
  await key('t')
  await page.keyboard.down('Space')
  try {
    await wait('guns firing',s=>s.actions.includes('Guns')||s.fruit>3)
    const volley=await shot('volley')
    assert.equal(volley.missiles,fresh.missiles-1)
    assert.equal(volley.oranges,fresh.oranges-1)
    assert.equal(volley.peels,fresh.peels-1)
    assert.notEqual(volley.target,fresh.target)
    await wait('sustained fire',s=>s.ticks>volley.ticks+180)
    await shot('hot')
  }finally{await page.keyboard.up('Space')}
  await page.keyboard.down('r')
  try{
    const reloaded=await wait('practice reset',s=>s.range&&s.missiles===fresh.missiles)
    assert.equal(reloaded.campaign,false)
  }finally{await page.keyboard.up('r')}
  await home()
  await select('Free Flight')
  await select('Florida chart')
  await key('ArrowRight')
  await select('Start here')
  await airborne()
  const moved=await shot('relocated')
  assert.equal(moved.destination,1)
  assert.ok(moved.origin.some(v=>v!==0))
  await home()
  await select('Extras')
  await select('Bath Time’s Over')
  const replay=await wait('Extras screening',s=>s.mode==='opening'&&s.sceneSeconds>1)
  assert.equal(replay.movie,film)
  if(film){
    await page.evaluate(()=>document.querySelector('#opening-film').dispatchEvent(new Event('error')))
    const live=await wait('live fallback',s=>s.mode==='opening'&&!s.movie&&s.sceneSeconds>=replay.sceneSeconds)
    assert.ok(heard(live,'film/bath_times_over'))
  }
  await shot('replay')
  await skip('opening')
  await wait('Extras return',s=>s.page==='extras'&&heard(s,'title'))
  await key('Escape')
  const end=await shot('back')
  assert.equal(end.page,'title')
  assert.equal(end.misses,0)
  assert.equal(end.guesses,0)
  assert.deepEqual(errors,[])
  console.log('Campaign, title, pause, save, range and replay passed.')
} finally {
  await app.close()
  rmSync(profile,{recursive:true,force:true})
}
