import { strict as assert } from 'node:assert'
import { mkdirSync, writeFileSync, readFileSync } from 'node:fs'
import { resolve } from 'node:path'
import { blankFrames } from './compositor.mjs'

// Keep automation in its own profile and off the pilot's desktop. A visible
// timing run can opt in with VISIBLE_QA=1. The game itself has no test switches.
export async function testWindow(instance) {
  const page=await instance.firstWindow()
  if(process.env.VISIBLE_QA!=='1')await instance.evaluate(({app,BrowserWindow})=>{
    const win=BrowserWindow.getAllWindows()[0]
    win.webContents.setBackgroundThrottling(false)
    app.hide()
  })
  return page
}

export const events = (page,expectedCancellation) => {
  const errors=[]
  page.on('pageerror',e=>errors.push(e.message))
  page.on('requestfailed',req=>{
    if(!expectedCancellation?.(req))errors.push([req.url(),req.failure()?.errorText])
  })
  page.on('response',r=>{ if(r.status()>=400) errors.push([r.status(),r.url()]) })
  page.on('console',msg=>{if(['warning','error'].includes(msg.type())) console.log(msg.text().slice(0,360))})
  return errors
}

// The first callback sets both baselines. Count submissions between the
// same display timestamps used for cadence, including any repeated frames.
export async function sampleDisplay(count,source=globalThis) {
  const next=()=>new Promise(resolve=>source.requestAnimationFrame(resolve))
  const raw=[]
  let last=await next()
  const first=last,from=source.game.frames
  for(let i=0;i<count;i++) {
    const stamp=await next()
    raw.push(stamp-last)
    last=stamp
  }
  const frames=source.game.frames-from
  const sorted=raw.toSorted((a,b)=>a-b)
  const middle=(sorted[Math.floor((count-1)/2)]+sorted[Math.floor(count/2)])/2
  const pct=p=>+sorted[Math.ceil(p*count)-1].toFixed(2)
  const elapsedMs=last-first
  // fps tracks the display callback. A repeated picture counts there once,
  // and never counts as another game submission.
  return {resolution:source.game.resolution,frames,elapsedMs,fps:+(count*1000/elapsedMs).toFixed(2),
    submitted_fps:+(frames*1000/elapsedMs).toFixed(2),
    median:+middle.toFixed(2),p95:pct(.95),p99:pct(.99),max:pct(1),
    overTwice:raw.filter(ms=>ms>2*middle).length,raw}
}

export const aircraft=[['Tangent','tangent'],['Pulp Wagon','pulp_wagon'],['Zephyr Peel','zephyr_peel']]

// A press and release inside one display frame can miss the next
// fixed input sample. Keep Space down across three game submissions.
export async function quickFlight(page) {
  await page.keyboard.down('Space')
  try {
    const start=await page.evaluate(()=>game.frames)
    await page.waitForFunction(from=>game.frames>=from+3||game.state==='failed',start)
    assert.equal(await page.evaluate(()=>game.state),'playing')
  } finally {await page.keyboard.up('Space')}
}

// The renderer can submit frames while cloud preparation keeps the cover
// visible and the flight clock stopped. Report a startup failure immediately.
export function startupSettled(surface) {
  const {game,document}=surface??globalThis
  return game?.state==='failed'||(game?.state==='playing'&&game.frames>6&&
    document.getElementById('cover')?.hidden===true)
}

export function controls(page,folder) {
  mkdirSync(folder,{recursive:true})
  const frames=async n=>page.evaluate(async n=>{
    let left=n
    while(left-->0){
      if(window.game?.state==='failed') throw new Error(game.error)
      await new Promise(r=>requestAnimationFrame(r))
    }
  },n)
  const state=()=>page.evaluate(async()=>{
    if (game.state==='failed')throw new Error(game.error)
    return (await game.snapshot()).game
  })
  const key=async value=>{
    await page.keyboard.down(value)
    await frames(3)
    await page.keyboard.up(value)
    await frames(4)
  }
  const hold=async (input,n)=>{
    const list=[input].flat()
    for(const value of list)await page.keyboard.down(value)
    await frames(n)
    for(const value of list.reverse())await page.keyboard.up(value)
    await frames(3)
  }
  const ready=async ()=>{
    await page.waitForFunction(startupSettled,null,{timeout:120000})
    const start=await page.evaluate(()=>({state:game.state,error:game.error,resolution:game.resolution,support:game.support}))
    assert.equal(start.state,'playing',start.error)
    assert.equal(await page.locator('#quality').isVisible(),false)
    await frames(5)
    return start
  }
  const shot=async name=>{
    await frames(2)
    const s=await state()
    const path=resolve(folder,name)
    writeFileSync(path+'.json',JSON.stringify(s,null,2))
    const png=await page.screenshot({path:path+'.png',timeout:45000})
    const empty=await blankFrames(page,[png.toString('base64')],'image/png')
    if(empty.length) {
      const view=await page.evaluate(()=>({
        frames:game.frames,resolution:game.resolution,
        held:!document.querySelector('#held-view')?.hidden,
        visibility:document.visibilityState
      }))
      assert.fail('Blank picture at '+name+' '+JSON.stringify(view))
    }
    console.log(name,s.page,s.selected||s.camera,s.position,s.guesses,s.misses)
    return s
  }
  const select=async label=>{
    let s=await state()
    for(let i=0;i<28&&s.selected!==label;i++) {
      await key('ArrowDown')
      s=await state()
    }
    assert.equal(s.selected,label,'Menu '+s.page)
    await key('Enter')
  }
  const chooseAircraft=async name=>{
    for(let i=0;i<aircraft.length&&(await state()).selectedAircraft!==name;++i)await select('Aircraft')
    assert.equal((await state()).selectedAircraft,name)
  }
  const time=async (n,tag)=>{
    const data=await page.evaluate(sampleDisplay,n)
    writeFileSync(resolve(folder,tag+'-frames.json'),JSON.stringify(data))
    console.log(tag,{...data,raw:undefined})
    return data
  }
  return {state,key,hold,shot,ready,frames,select,chooseAircraft,time}
}

export async function fly(page,folder,options={}) {
  const {state,key,hold,shot,ready,frames,select,time}=controls(page,folder)
  const start=await ready()
  console.log('Started',start.resolution)
  const title=await shot('title')
  assert.equal(title.page,'title')
  if (!options.approachOnly) {
    if (options.menu) {
      await select('Options')
      await shot('options')
      await select('Sound')
      await key('ArrowLeft')
      await shot('sound')
      await key('ArrowRight')
      await key('Escape')
      await select('Graphics')
      await shot('graphics')
      await key('Escape')
      await select('Controls')
      await select('Edit bindings')
      await shot('bindings')
      for(let i=0;i<3;i++)await key('Escape')
      assert.equal((await state()).page,'title')
    }
    await key('Space')
    await frames(75)
    const flight=await shot('departure')
    assert.equal(flight.mode,'easy')
    assert.ok(flight.ticks>0&&flight.speed_mps>0)
    if(options.timing)await time(240,'departure')
    await key('z')
    await frames(40)
    assert.match((await shot('cockpit')).camera,/Cockpit/)
    await key('z')
    await frames(38)
    assert.match((await shot('pilot')).camera,/Pilot/)
    await key('z')
    await frames(32)
    assert.match((await state()).camera,/Chase/)
    await hold('d',28)
    await key('p')
    await frames(38)
    const frozen=await shot('photo')
    assert.equal(frozen.mode,'photo')
    assert.equal(frozen.pathPrepared,false)
    assert.equal(frozen.pathAvailable,false)
    assert.equal(frozen.pathTechnique,'Raster')
    assert.match(frozen.pathReason,/^WebGPU/)
    await key('t')
    await key('n')
    await hold('d',16)
    const moved=await state()
    assert.equal(moved.ticks,frozen.ticks)
    assert.notDeepEqual(moved.photoEye,frozen.photoEye)
    assert.equal(moved.pathPreferred,frozen.pathPreferred)
    assert.equal(moved.pathDenoise,frozen.pathDenoise)
    assert.equal(moved.pathRequested,false)
    assert.equal(moved.pathDrawn,false)
    assert.equal(moved.pathSamples,0)
    await key('p')
    assert.equal((await state()).pathRequested,false)
    await key('m')
    assert.equal((await shot('chart')).page,'map')
    const places=JSON.parse(readFileSync('data/pois.json')).pois
    const index=places.findIndex(place=>place.id==='sunshine-skyway')+1
    assert.ok(index>0)
    for(let i=0;i<index;i++)await key('ArrowRight')
    await shot('selected')
    await select('Fly from here')
    await frames(160)
    const bay=await shot('skyway')
    assert.equal(bay.destination,index)
    assert.equal(bay.misses,0)
    if(options.timing)await time(360,'tampa-bay')
    await key('Escape')
    await shot('pause')
    await select('Save position')
    await frames(25)
    assert.ok((await state()).bookmark)
    await key('Escape')
    await select('Return to title')
    await frames(60)
    await page.reload()
    await ready()
    await select('Free Flight')
    assert.ok((await shot('free-flight')).bookmark)
    await select('Resume flight')
    await frames(75)
    assert.equal((await shot('resumed')).destination,index)
    await key('Escape')
    await select('Return to title')
    await select('Free Flight')
    await select('Take off')
    const runway=await shot('runway')
    assert.equal(runway.grounded,true)
    await key('Escape')
    await select('Return to title')
  }
  await select('Free Flight')
  await select('Landing practice')
  const approach=await shot('approach')
  assert.equal(approach.grounded,false)
  if(options.landing) {
    const limit=Date.now()+120000
    for (;;) {
      const s=await state()
      if(s.landed&&s.speed_mps<1)break
      assert.ok(Date.now()<limit,'Landing timed out at '+s.position+' speed '+s.speed_mps)
      await frames(22)
    }
    const landed=await shot('landed')
    assert.ok(landed.landed)
    assert.equal(landed.guesses,0)
  }
}
