// Compare the real-time briefing with the first seconds of flying. Read C++
// state occasionally to label the shots. Never wait for the GPU in the loop.
import assert from 'node:assert/strict'
import {readFileSync,writeFileSync} from 'node:fs'
import {join} from 'node:path'
import {chromium,firefox,webkit} from 'playwright'
import {controls,events} from './scenario.mjs'
import {serve} from '../site/serve.mjs'

export async function record({probeMs,flightMs}) {
  const rows=[],states=[]
  let next=0,busy=false,landed,failed
  let label='menu',width=0,height=0,tier
  const start=performance.now()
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
        label=s.mode==='briefing'?s.scene:s.mode
        if(!landed&&s.mode==='easy'&&s.viewReady)landed=performance.now()-start
        states.push({at:performance.now()-start,label,seconds:s.sceneSeconds,ticks:s.ticks,
          ready:s.viewReady,tier:s.tier,guesses:s.guesses,misses:s.misses,commit:s.commit})
      }).catch(error=>{failed=String(error)})
    }
    if(width!==r.width||height!==r.height||tier!==r.tier){
      width=r.width;height=r.height;tier=r.tier
      states.push({at,resolution:r})
    }
    rows.push([at,game.frames,label])
    if(landed&&at-landed>=flightMs)break
  }
  return {ua:navigator.userAgent,viewport:[innerWidth,innerHeight,devicePixelRatio],states,rows}
}

export function report({rows,states}){
  const groups={}
  for(let i=1;i<rows.length;i++){
    const [t,f,label]=rows[i]
    const [time,frame]=rows[i-1]
    const keys=label.startsWith('B0')?[label,'briefing']:[label]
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
  return {groups,resolutions:states.filter(x=>x.resolution).map(({at,resolution:r})=>
    [Math.round(at),r.mode,r.tier,r.width,r.height,r.reason])}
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
    assert.equal((await state()).selected,'New Campaign')
    const trace=page.evaluate(record,{probeMs,flightMs})
    await page.keyboard.down('Enter')
    await frames(3)
    await page.keyboard.up('Enter')
    const samples=await trace
    samples.titleMs=titleMs
    const summary=report(samples)
    console.log(samples.ua,samples.viewport)
    console.table(summary.groups)
    console.log(summary.resolutions)
    writeFileSync(join(folder,'briefing.json'),JSON.stringify({summary,...samples}))
    for(const key of ['B01_Step','B02_Call','B03_Name','easy'])assert.ok(summary.groups[key],key)
    for(const s of samples.states.filter(s=>s.label)){
      assert.equal(s.guesses,0)
      assert.equal(s.misses,0)
    }
    await shot('runway')
    assert.deepEqual(errors,[])
  } finally {
    await browser.close()
    local?.server.close()
  }
}
