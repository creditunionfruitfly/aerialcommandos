// Stress lighting as the jet crosses the probe field at the longest web step.
import assert from 'node:assert/strict'
import {mkdirSync,readFileSync,writeFileSync} from 'node:fs'
import {join} from 'node:path'
import {chromium} from 'playwright'
import {serve} from '../site/serve.mjs'
import {events} from './scenario.mjs'

const read=name=>JSON.parse(readFileSync('data/art/'+name+'.json'))
const run=read('continuity').pilot_run
const tier=process.env.TIER??'medium'
const expected=['low','medium','high'].indexOf(tier)
assert.ok(expected>=0,'Unknown quality '+tier)
const limit=read('fit').motion.max_average_step
const local=process.argv[2]?null:await serve()
const browser=await chromium.launch({channel:'chromium'})
try {
  const [width,height]=run.viewport
  const page=await browser.newPage({viewport:{width,height}})
  const errors=events(page)
  const url=new URL(process.argv[2]??local.url)
  url.search=new URLSearchParams({script:1,locale:'en-US',quality:tier})
  await page.goto(url.href)
  await page.waitForFunction(()=>['script','failed'].includes(window.game?.state),null,{timeout:120000})
  const {samples,images}=await page.evaluate(async r=>{
    if(game.state!=='script')throw Error(game.error)
    const view=document.querySelector('#view')
    const thumb=document.createElement('canvas')
    thumb.width=r.preview[0]
    thumb.height=r.preview[1]
    const ctx=thumb.getContext('2d',{willReadFrequently:true})
    const [left,top,right,bottom]=r.crop
    async function step(held=0,edge=0,observe=false) {
      // The host waits for the next animation frame immediately after submission.
      // Copy before the compositor consumes the WebGPU canvas.
      const raf=window.requestAnimationFrame
      if(observe)window.requestAnimationFrame=cb=>{
        ctx.drawImage(view,0,0,thumb.width,thumb.height)
        return raf.call(window,cb)
      }
      try {
        if(await game.step(r.step_s,held|edge,edge,0,0,observe,false)<0)throw Error(game.error)
      } finally {window.requestAnimationFrame=raf}
    }
    const camera=1<<r.camera_key
    for(let i=0;i<r.straight;i++)await step()
    for(let i=0;i<r.cockpit;i++)await step(0,i?0:camera)
    for(let i=0;i<r.bank;i++)await step(1<<r.bank_key)
    for(let i=0;i<r.settle;i++)await step()
    for(let i=0;i<r.pilot;i++)await step(0,i?0:camera)
    const samples=[],images=[]
    for(let i=0;i<r.frames;i++) {
      await step(0,0,true)
      const {camera,ticks,tier,guesses,shifts,continuousProbes}=(await game.snapshot()).game
      const pixels=ctx.getImageData(left,top,right-left,bottom-top).data
      let light=0
      for(let j=0;j<pixels.length;j+=4)light+=pixels[j]+2*pixels[j+1]+pixels[j+2]
      samples.push({camera,ticks,tier,guesses,shifts,continuousProbes,mean:light/pixels.length})
      images.push(thumb.toDataURL('image/png').split(',')[1])
    }
    return {samples,images}
  },run)
  const folder=process.env.EVIDENCE_DIR??'builds/qa/lighting'
  mkdirSync(folder,{recursive:true})
  const differences=samples.map(({mean},i)=>i?Math.abs(mean-samples[i-1].mean):0)
  const peak=Math.max(...differences)
  const index=differences.indexOf(peak)
  const around=step=>[Math.max(0,step-1),step,Math.min(step+1,samples.length-1)]
  for(const i of new Set([0,...around(index),...around(run.reference_step)])) {
    writeFileSync(join(folder,'pilot-'+i+'.png'),Buffer.from(images[i],'base64'))
  }
  writeFileSync(join(folder,'pilot.json'),JSON.stringify({peak,index,samples},null,2))
  console.log({frames:samples.length,tier:samples[0].tier,peak,index,limit})
  assert.deepEqual(errors,[])
  assert.equal(samples.length,run.frames)
  for(const [i,s] of samples.entries()) {
    assert.match(s.camera,/^Pilot/)
    assert.equal(s.tier,expected)
    assert.equal(s.guesses,0)
    if(s.continuousProbes!==undefined)assert.equal(s.continuousProbes,expected>0,'Flight light profile at frame '+i)
    assert.ok(s.mean>0 && s.mean<255,'Empty or saturated image')
    if(i)assert.ok(s.ticks>samples[i-1].ticks,'Simulation stalled')
  }
  assert.ok(samples.at(-1).shifts>samples[0].shifts,'No change of origin during the pilot view')
  assert.ok(peak<=limit,'Pilot illumination jumped at frame '+index)
} finally {
  await browser.close()
  local?.server.close()
}
