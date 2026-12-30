// Compare the real-time briefing with the first seconds of flying. Read C++
// state occasionally to label the shots. Never wait for the GPU in the loop.
import assert from 'node:assert/strict'
import {readFileSync,writeFileSync} from 'node:fs'
import {join} from 'node:path'
import {chromium,firefox,webkit} from 'playwright'
import {controls,events} from './scenario.mjs'
import {serve} from '../site/serve.mjs'

export async function record({probeMs,flightMs}) {
  const rows=[],states=[],media=[]
  let next=0,busy=false,landed,failed
  let label='menu',width=0,height=0,tier
  const start=performance.now()
  // Observe from before Enter. A rejected movie can be gone before the
  // first state probe. Use the same wall clock for the film and B01.
  const mark=(kind,fields={})=>media.push({kind,at:performance.now()-start,...fields})
  const events=['loadedmetadata','waiting','playing','ended','error']
  const notice=({target,type})=>{
    if(target.id==='opening-film') {
      mark(type,{seconds:target.currentTime,...(type==='error'?{code:target.error?.code,message:target.error?.message}:{})})
    } else if(type==='error'&&target.parentNode?.id==='opening-film')mark('caption-error')
  }
  let badge,holding=false
  const progress=()=>Number(badge?.textContent.match(/(\d+)%$/)?.[1]??0)
  const observer=new MutationObserver(changes=>{
    for(const row of changes){
      if(row.target===badge){
        const next=progress()>0
        if(next&&!holding)mark('holding')
        holding=next
        continue
      }
      for(const node of row.addedNodes){
        // data/delivery.json and tools/film/encode.py specify High 4.1 and AAC.
        if(node.id==='opening-film')mark('attached',{codec:node.canPlayType('video/mp4; codecs="avc1.640029, mp4a.40.2"')})
        if(node.id==='film-skip'){
          badge=node
          observer.observe(badge,{childList:true})
        }
      }
      for(const node of row.removedNodes)if(node.id==='opening-film')mark('removed',{progress:progress()})
    }
  })
  observer.observe(document.body,{childList:true})
  for(const kind of events)document.addEventListener(kind,notice,true)
  try {
    for(;;){
      const stamp=await new Promise(resolve=>requestAnimationFrame(resolve))
      const at=stamp-start
      if(game.state==='failed'||failed)throw Error(failed||game.error)
      if(at>180000)throw Error('No flight after '+label)
      const r=game.resolution
      if(at>=next&&!busy){
        next=at+probeMs
        busy=true
        game.snapshot().then(({game:s})=>{
          busy=false
          label=s.mode==='briefing'?(s.briefPreparing?'preflight':s.scene):s.mode
          if(!landed&&s.mode==='easy'&&s.viewReady)landed=performance.now()-start
          states.push({at:performance.now()-start,label,seconds:s.sceneSeconds,ticks:s.ticks,
            ready:s.viewReady,tier:s.tier,guesses:s.guesses,misses:s.misses,commit:s.commit,
            compactFocus:s.compactFocus,poseSpanBytes:s.poseSpanBytes,visibleTankers:s.visibleTankers})
        }).catch(error=>{failed=String(error)})
      }
      if(width!==r.width||height!==r.height||tier!==r.tier){
        width=r.width;height=r.height;tier=r.tier
        states.push({at,resolution:r})
      }
      rows.push([at,game.frames,label])
      if(landed&&at-landed>=flightMs)break
    }
  } finally {
    observer.disconnect()
    for(const kind of events)document.removeEventListener(kind,notice,true)
  }
  return {ua:navigator.userAgent,viewport:[innerWidth,innerHeight,devicePixelRatio],states,rows,media}
}

export function report({rows,states,media=[]}){
  const groups={}
  for(let i=1;i<rows.length;i++){
    const [t,f,label]=rows[i]
    const [time,frame]=rows[i-1]
    const keys=label.startsWith('B0')?[label,'briefing','briefingTotal']:
      label==='preflight'?[label,'briefingTotal']:[label]
    for(const key of keys){
      const s=groups[key]??={ms:[],draws:0}
      s.ms.push(t-time)
      s.draws+=f-frame
    }
  }
  for(const [name,{ms,draws}] of Object.entries(groups)){
    const elapsed=ms.reduce((sum,v)=>sum+v,0)
    ms.sort((a,b)=>a-b)
    const pct=p=>+ms[Math.ceil(ms.length*p)-1].toFixed(2)
    groups[name]={seconds:+(elapsed/1000).toFixed(2),frames:draws,
      fps:+(1000*draws/elapsed).toFixed(2),repeats:ms.length-draws,
      median:pct(.5),p95:pct(.95),p99:pct(.99),max:pct(1)}
  }
  // Preserve the whole wait from New Campaign. The first observed moving
  // frame is an upper bound with the snapshot probe's sampling interval.
  const firstMotion=states.find(s=>s.label?.startsWith('B0')&&s.seconds>0)
  const firstPose=states.find(s=>s.label==='preflight')
  const b01=states.find(s=>s.label==='B01_Step'&&s.seconds>0)
  const event=kind=>media.find(e=>e.kind===kind)
  const attached=event('attached'),playing=event('playing'),ended=event('ended'),removed=event('removed')
  const errors=media.filter(e=>e.kind==='error'||e.kind==='caption-error')
  // MEDIA_ERR_SRC_NOT_SUPPORTED alone can also mean a bad file or URL.
  // Require an independent negative codec probe and no successful decode.
  const unsupported=attached?.codec===''&&!event('loadedmetadata')&&!playing&&
    errors.length>0&&errors.every(e=>e.kind==='error'&&e.code===4)
  let outcome='interrupted'
  if(errors.length)outcome=unsupported?'no-codec':'error'
  else if(!attached)outcome='absent'
  else if(removed&&ended&&playing)outcome='ended'
  else if(!ended&&event('holding')&&removed?.progress>0)outcome='skipped'
  const waits=[]
  let waiting
  for(const e of media){
    if(e.kind==='waiting')waiting??=e
    if(waiting&&['playing','ended','removed','error','caption-error'].includes(e.kind)){
      waits.push({at:waiting.at,seconds:waiting.seconds,until:e.kind,durationMs:e.at-waiting.at})
      waiting=null
    }
  }
  const ms=e=>e?Math.round(e.at):null
  const end=ended??removed
  const film={outcome,attachedMs:ms(attached),playingMs:ms(playing),holdingMs:ms(media.findLast(e=>e.kind==='holding')),
    skippedMs:outcome==='skipped'?ms(removed):null,endedMs:ms(ended),removedMs:ms(removed),
    lastProgress:removed?.progress??0,firstB01Ms:ms(b01),handoffMs:b01&&end?Math.round(b01.at-end.at):null,
    waits,waitingMs:Math.round(waits.reduce((sum,w)=>sum+w.durationMs,0))}
  return {groups,film,firstPoseMs:firstPose?Math.round(firstPose.at):null,
    firstMotionMs:firstMotion?Math.round(firstMotion.at):null,resolutions:states.filter(x=>x.resolution).map(({at,resolution:r})=>
    [Math.round(at),r.mode,r.tier,r.width,r.height,r.reason])}
}

export function checkMovieHold(lastProgress){
  // Opening::update closes the element before painting the final 100%.
  // The previous badge must be within one clamped input step of the end.
  const {simulation:{skip_hold_s}}=JSON.parse(readFileSync('data/play.json'))
  const {screen:{brief_frame_limit_s}}=JSON.parse(readFileSync('data/cinema.json'))
  assert.ok(lastProgress>=100*(1-brief_frame_limit_s/skip_hold_s),'Movie vanished during a partial hold')
}

export function checkFilm(film,expected){
  // Only the skip probe can pass without a decoder. A decoded screening
  // must be seen playing and reach the browser's own ended event.
  if(!(expected==='skipped'&&film.outcome==='no-codec'))assert.equal(film.outcome,expected)
  if(film.outcome==='skipped')checkMovieHold(film.lastProgress)
  assert.notEqual(film.firstB01Ms,null,'No moving shot on the steps')
  if(expected!=='absent')assert.ok(film.removedMs!==null&&film.handoffMs>=0,'Missing handoff to the briefing')
}

if(import.meta.main){
  const {briefing_probe_ms:probeMs,runway_sample_ms:flightMs}=JSON.parse(readFileSync('data/measurement.json'))
  const target=process.argv[2]
  const local=target?null:await serve()
  const folder=process.env.EVIDENCE_DIR??'builds/qa/briefing'
  const engine=process.env.BROWSER??'chromium'
  const browser=await ({chromium,firefox,webkit})[engine].launch({
    headless:process.env.VISIBLE_QA!=='1',
    ...(engine==='chromium'?{channel:'chromium'}:{})
  })
  try {
    const page=await browser.newPage({viewport:{width:1440,height:900},deviceScaleFactor:2})
    const errors=events(page)
    page.on('crash',()=>console.error('Player crashed'))
    page.on('console',msg=>{
      if(/Sound ".+?"[\s\S]*it was skipped/i.test(msg.text()))errors.push(msg.text())
    })
    const {ready,select,state,shot,frames}=controls(page,folder)
    const start=Date.now()
    await page.goto(target??local.url)
    // Cold Metal pipeline compilation in Firefox can exceed the ordinary
    // ready() timeout. Count that separately from the moving scene.
    await page.waitForFunction(()=>game.state==='failed'||game.state==='playing',null,{timeout:360000})
    const setup=await ready()
    const titleMs=Date.now()-start
    console.log('title',titleMs,setup.resolution)
    await select('Campaign')
    const campaign=await state()
    assert.equal(campaign.selected,'New Campaign')
    const trace=page.evaluate(record,{probeMs,flightMs})
    trace.catch(()=>{}) // A separate input failure can close the page before the await below.
    await page.keyboard.down('Enter')
    await frames(3)
    await page.keyboard.up('Enter')
    if(campaign.filmReady){
      // Exercise the normal hold-to-skip path. Some players have no H.264
      // decoder and go straight to the live scene.
      const movie=page.locator('#opening-film')
      if((await state()).movie){
        await page.keyboard.down('q')
        try{await movie.waitFor({state:'detached',timeout:45000})}
        finally{await page.keyboard.up('q')}
      }
    }
    const samples=await trace
    samples.titleMs=titleMs
    const summary=report(samples)
    console.log(samples.ua,samples.viewport)
    console.log('First pose and first motion from New Campaign (ms)',summary.firstPoseMs,summary.firstMotionMs)
    console.log('Opening and handoff',summary.film)
    console.table(summary.groups)
    console.log(summary.resolutions)
    writeFileSync(join(folder,'briefing.json'),JSON.stringify({summary,...samples}))
    checkFilm(summary.film,campaign.filmReady?'skipped':'absent')
    for(const key of ['B01_Step','B02_Call','B03_Name','easy'])assert.ok(summary.groups[key],key)
    for(const s of samples.states.filter(s=>s.label)){
      if(s.label==='preflight')assert.equal(s.seconds,0,'Dialogue clock ran during preparation')
      assert.equal(s.guesses,0)
      assert.equal(s.misses,0)
    }
    await shot('runway')
    // A deliberately skipped movie can cancel its in-flight range request.
    const canceled=e=>summary.film.outcome==='skipped'&&Array.isArray(e)&&/\/bath-times-over\.mp4$/.test(e[0])&&
      /^(?:net::ERR_ABORTED|NS_BINDING_ABORTED|Load request cancelled)$/.test(e[1])
    assert.deepEqual(errors.filter(e=>!canceled(e)),[])
  } finally {
    await browser.close()
    local?.server.close()
  }
}
