// Drive the installed game with ordinary keys, in a separate empty pilot profile.
import {strict as assert} from 'node:assert'
import {existsSync,mkdtempSync,readFileSync,rmSync,statSync,writeFileSync} from 'node:fs'
import {resolve,join} from 'node:path'
import {tmpdir} from 'node:os'
import {_electron} from 'playwright'
import {controls,testWindow} from '../qa/scenario.mjs'
import {campaignEvents} from '../qa/interruptions.mjs'

const milestone=process.argv[2]??'M2'
const title='Capy Aerial Commandos'
const drill=JSON.parse(readFileSync('tests/flights/wakes.json')).steps
const bow=drill.find(step=>step.wait).frames
const dive=drill.find(step=>step.hold?.includes('w')).frames
const tickHz=JSON.parse(readFileSync('data/flight/easy.json')).tick_hz
const wakeSide=JSON.parse(readFileSync('data/sea/geography.json')).map.wake_pixels
const contents=resolve('builds',milestone,title+'.app/Contents')
const executablePath=join(contents,'MacOS',title)
const movie=join(contents,'Resources/app/web/bath-times-over.mp4')
const film=existsSync(movie)
const folder=process.env.EVIDENCE_DIR??resolve('builds',milestone,'campaign')
const profile=mkdtempSync(join(tmpdir(),'capy-campaign-'))
const app=await _electron.launch({executablePath,args:['--user-data-dir='+profile],timeout:90000})
try {
  const page=await testWindow(app)
  // Keep the decoder's audio clock running. Process-wide muting stalled
  // the MP4 at frame zero in a hidden window on the M5.
  await app.evaluate(({BrowserWindow})=>BrowserWindow.getAllWindows()[0].webContents.setAudioMuted(true))
  const {errors,interrupt,skipMovie,expectRetry}=campaignEvents(page,film?statSync(movie).size:0)
  page.on('console',msg=>{if(msg.text().includes('so it was skipped'))errors.push(msg.text())})
  // The test profile supplies both answers to the native confirmation. Never
  // leave an interactive dialog behind when a failing test closes the player.
  await app.evaluate(({dialog})=>{
    globalThis.questions=[]
    globalThis.leaveFlight=1
    dialog.showMessageBoxSync=(_,opts)=>{
      globalThis.questions.push(opts)
      return globalThis.leaveFlight
    }
  })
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
  const skip=reason=>skipMovie(reason,async()=>{
    await page.keyboard.down('q')
    try {await wait(reason,s=>s.mode!=='opening')}
    finally {await page.keyboard.up('q')}
    await frames(2)
  })
  const home=async()=>{
    await key('Escape')
    await select('Return to title')
    const front=await wait('title after flight',s=>s.page==='title')
    assert.ok(!front.campaign&&!front.range)
  }
  const airborne=async()=>wait('flyable scene',s=>s.mode==='easy'&&s.viewReady)
  const heard=(s,name)=>s.sound.voices.some(v=>v.heard&&v.sound===name)
  await ready()
  const first=await wait('logbook and title music',s=>s.logbook&&heard(s,'title'))
  assert.equal(first.savedCampaign,false)
  await shot('title')
  assert.equal(first.filmReady,film)
  await select('Campaign')
  await select('New Campaign')
  if(film) {
    await wait('movie clock',s=>s.mode==='opening'&&s.sceneSeconds>1)
    assert.ok((await shot('intro')).movie)
    await key('q')
    assert.equal((await state()).mode,'opening')
    await skip('campaign skip')
  }
  // Copy the actual presented frames at the cut marks. Independent OS
  // screenshots can take longer than the interval between two short lines.
  const briefing=await page.evaluate(async()=>{
    const cues=[[.5,'steps'],[4.32,'bottle'],[5.65,'call-sign'],[6.55,'answer'],[9,'salute']]
    const seen=new Set()
    const copies=[]
    const start=performance.now()
    const canvas=document.querySelector('#view')
    for(;;) {
      const s=(await game.snapshot()).game
      if(performance.now()-start>90000)throw Error('Briefing stalled')
      if(s.mode==='easy'&&s.viewReady)break
      if(s.mode!=='briefing'||s.movie)throw Error('Expected live briefing, got '+s.mode)
      for(const v of s.sound.voices)if(v.heard)seen.add(v.sound)
      if(!cues.length||s.sceneSeconds<cues[0][0])continue
      const [mark,name]=cues.shift()
      const image=document.createElement('canvas')
      image.width=Math.min(1280,canvas.width)
      image.height=Math.round(image.width*canvas.height/canvas.width)
      image.getContext('2d').drawImage(canvas,0,0,image.width,image.height)
      copies.push({name,mark,s,image})
    }
    if(cues.length)throw Error('Missed the end of the briefing')
    return {heard:[...seen],frames:copies.map(({name,mark,s,image})=>({
      name,mark,s,png:image.toDataURL('image/png').split(',')[1]}))}
  })
  for(const {name,mark,s,png} of briefing.frames) {
    writeFileSync(join(folder,name+'.png'),Buffer.from(png,'base64'))
    writeFileSync(join(folder,name+'.json'),JSON.stringify(s,null,2))
    console.log(name,s.scene,s.sceneSeconds)
    assert.equal(s.guesses,0)
    assert.ok(s.sceneSeconds-mark<.5)
  }
  console.log('Briefing voices',briefing.heard)
  assert.equal(briefing.heard.filter(name=>name.includes('m01_brief_')).length,4)
  assert.ok(briefing.heard.includes('loops/loop_tangent_idle'),'Missing ramp idle')
  const takeoff=await airborne()
  assert.ok(takeoff.campaign)
  assert.equal(takeoff.sound.failed,0)
  assert.equal(takeoff.sound.skipped,0)
  await wait('takeoff radio',s=>heard(s,'vo/vo_honeybell_m01_takeoff_01'))
  assert.ok((await shot('runway')).grounded)
  const settled=await wait('flight idle',s=>heard(s,'loops/loop_tangent_idle')&&s.ticks>=tickHz)
  assert.equal(settled.sound.voices.filter(v=>v.sound==='loops/loop_tangent_idle').length,1,
    'The ramp idle must stop when the flight engine takes over')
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
  await app.evaluate(({BrowserWindow})=>{
    globalThis.leaveFlight=0
    BrowserWindow.getAllWindows()[0].close()
  })
  await frames(8)
  const asks=await app.evaluate(()=>{
    globalThis.leaveFlight=1
    return globalThis.questions
  })
  assert.equal(asks.length,1)
  assert.equal(asks[0].defaultId,0)
  assert.equal(asks[0].cancelId,0)
  assert.ok((await state()).campaign)
  await home()
  await select('Free Flight')
  await select('Florida chart')
  await key('ArrowDown')
  assert.equal((await state()).selected,'Start here')
  await key('Escape')
  await key('Escape')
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
  // Start with a cool barrel. Shooting during the pitch change leaves
  // a line of splashes that crosses several patches in the foam texture.
  const pass=await wait('reach the boats',s=>s.ticks>=bow)
  await page.keyboard.down('Space')
  try {
    await page.keyboard.down('w')
    let low
    try {low=await wait('aim at the water',s=>s.ticks>=pass.ticks+dive)}
    finally {await page.keyboard.up('w')}
    console.log('Water pass',pass.ticks,low.ticks,low.position)
    const wash=await wait('cross workboat wakes',s=>(s.wakeRows-1)*4>=wakeSide||s.result!==0,75000)
    console.log('Wake rows',wash.wakeRows,'at tick',wash.ticks)
    assert.equal(wash.result,0)
    await shot('wakes')
  }finally{await page.keyboard.up('Space')}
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
  const screening=await shot('screening-room')
  assert.equal(screening.page,'extras')
  if(film){
    await select('Bath Time’s Over')
    const replay=await wait('Extras screening',s=>s.mode==='opening'&&s.sceneSeconds>1)
    assert.ok(replay.movie)
    await shot('replay')
    await interrupt('forced decoder failure',async()=>{
      await page.evaluate(()=>document.querySelector('#opening-film').dispatchEvent(new Event('error')))
      await wait('decoder recovery',s=>s.page==='extras'&&s.mode==='title'&&heard(s,'title'))
    })
    await shot('unavailable')
    const retry=expectRetry()
    await select('Bath Time’s Over')
    await wait('fresh screening',s=>s.mode==='opening'&&s.movie&&s.sceneSeconds>1)
    const decoded=await page.locator('#opening-film').evaluate(movie=>{
      const q=movie.getVideoPlaybackQuality()
      const buffered=Array.from({length:movie.buffered.length},(_,i)=>[movie.buffered.start(i),movie.buffered.end(i)])
      return {currentSrc:movie.currentSrc,seconds:movie.currentTime,buffered,ready:movie.readyState,
        frameReady:movie.readyState>=movie.HAVE_CURRENT_DATA,network:movie.networkState,error:movie.error?.code,paused:movie.paused,ended:movie.ended,
        presented:q.totalVideoFrames-q.droppedVideoFrames,size:[movie.videoWidth,movie.videoHeight]}
    })
    console.log('Fresh Extras read',retry.range,decoded)
    assert.deepEqual(errors,[])
    assert.ok(retry.range,'No new validated range after decoder failure')
    assert.equal(decoded.currentSrc,retry.url)
    assert.deepEqual(decoded.size,JSON.parse(readFileSync('data/art/opening.json')).delivery)
    assert.ok(decoded.frameReady&&!decoded.error&&!decoded.paused&&!decoded.ended&&decoded.presented>0&&decoded.seconds>1)
    assert.ok(decoded.buffered.some(([a,b])=>a<=decoded.seconds&&decoded.seconds<=b))
    await skip('Extras skip')
    await wait('Extras return',s=>s.page==='extras'&&heard(s,'title'))
  }else assert.equal(screening.selected,'Credits')
  assert.equal(await page.locator('#opening-film').count(),0)
  await key('Escape')
  const end=await shot('back')
  assert.equal(end.page,'title')
  assert.equal(end.misses,0)
  assert.equal(end.guesses,0)
  assert.deepEqual(errors,[])
  await select('Campaign')
  await select('Continue')
  assert.ok((await airborne()).campaign)
  assert.deepEqual(errors,[])
  console.log('Campaign, title, pause, save, range and Extras passed. Film enabled:',film)
} finally {
  await app.evaluate(()=>{globalThis.leaveFlight=1}).catch(()=>{})
  await app.close()
  rmSync(profile,{recursive:true,force:true})
}
