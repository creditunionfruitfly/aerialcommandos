// Verify the live menu, including a change at constant canvas size. The
// aircraft and sea keep drawing while the pilot changes settings in Pause.
import {strict as assert} from 'node:assert'
import {writeFileSync} from 'node:fs'
import {resolve} from 'node:path'
import {chromium} from 'playwright'
import {serve} from '../site/serve.mjs'
import {controls,events} from './scenario.mjs'
import {watchDisplay} from './compositor.mjs'

const remote=process.argv[2]
const local=remote?null:await serve()
const browser=await chromium.launch({channel:'chromium'})
const folder=process.env.EVIDENCE_DIR??'builds/qa/presets'
try {
  const page=await browser.newPage({viewport:{width:960,height:540}})
  const errors=events(page)
  page.on('console',message=>{
    if(/Destroyed texture|Graphics error|validation error/i.test(message.text()))errors.push(message.text())
  })
  const {state,key,select,ready,frames,shot}=controls(page,folder)
  await page.goto(remote??local.url)
  const start=await ready()
  const log=[]
  const profiles=['auto','low','medium','high','cinematic']
  async function readyView() {
    const end=Date.now()+90000
    while(Date.now()<end) {
      const current=await state()
      if(current.viewReady)return current
    }
    throw Error('No view after switching presets')
  }
  async function adjust(label,direction,expected,samples,held=false) {
    const before=Date.now()
    const prior=await state()
    assert.equal(prior.selected,label)
    if(held) {
      // Even when loading the next preset takes a while, one press should
      // never skip a profile or toggle multisampling back off.
      await page.keyboard.down(direction)
      try {
        const from=await page.evaluate(()=>game.frames)
        await page.waitForFunction(begin=>game.state==='failed'||game.frames>=begin+40,from,{timeout:90000})
      } finally {await page.keyboard.up(direction)}
    } else await key(direction)
    const current=await readyView()
    assert.equal(current.page,prior.page)
    assert.equal(current.samples,samples)
    assert.equal(current.compactFocus,expected===0,'Only browser Auto uses compact focus')
    const size=await page.evaluate(()=>game.resolution)
    if(expected) {
      assert.equal(size.mode,'manual')
      assert.equal(current.tier,Math.min(expected-1,2))
      assert.equal(size.tier,profiles[Math.min(expected,3)])
    }else {
      assert.equal(size.mode,'auto')
      assert.equal(current.tier,profiles.indexOf(size.tier)-1,'Auto should match the tier selected by the host')
    }
    const change={page:current.mode,preset:profiles[expected],samples,latencyMs:Date.now()-before,
                  width:size.width,height:size.height}
    log.push(change)
    console.log(change.page,change.preset,change.samples,change.width,change.height,change.latencyMs+' ms')
  }
  async function verifyScaler(prepared,mode='Off') {
    await readyView()
    const {game:{upscalePrepared},rendering:{upscale}}=await page.evaluate(()=>game.snapshot())
    console.log('Upscaling',mode,upscalePrepared,upscale.active,upscale.reason)
    assert.equal(upscalePrepared,prepared)
    assert.equal(upscale.mode,mode)
    if(mode==='Off')assert.equal(upscale.active,'Off')
    else {
      assert.notEqual(upscale.active,'Off',upscale.reason)
      assert.ok(upscale.outputWidth>0)
      if(mode==='Quality')assert.ok(upscale.width<upscale.outputWidth)
    }
  }
  const enter=async()=>{
    await select('Options')
    await select('Graphics')
  }
  const back=async()=>{
    await key('Escape')
    await key('Escape')
  }
  console.log('Starting',start.resolution)
  assert.equal((await state()).compactFocus,true)
  await verifyScaler(false)
  await enter()
  // Fetch optional camera programs on the first explicit request. Watch
  // the compositor through the rebuild, turn Off, then reuse that pipeline.
  const scaling=await watchDisplay(page,folder,'scaler')
  await key('ArrowDown')
  await key('ArrowDown')
  await adjust('Upscaling','ArrowRight',0,1)
  await verifyScaler(true,'Native anti-aliasing')
  await adjust('Upscaling','ArrowLeft',0,1)
  await verifyScaler(true)
  await adjust('Upscaling','ArrowRight',0,1)
  await adjust('Upscaling','ArrowRight',0,1)
  await verifyScaler(true,'Quality')
  await frames(20)
  await scaling()
  await page.reload()
  await ready()
  await verifyScaler(true,'Quality')
  await enter()
  const title=await watchDisplay(page,folder,'title')
  for(const p of [1,2,3,4,0])await adjust('Preset','ArrowRight',p,p===4?4:1)
  // Preserve a manual setting across a restart. The adapter can still
  // prefer High when the stored manual selection was Performance.
  await adjust('Preset','ArrowRight',1,1,true)
  await frames(20)
  await title()
  await page.reload()
  const saved=await ready()
  assert.equal(saved.resolution.mode,'manual')
  assert.equal(saved.resolution.tier,'low')
  assert.equal((await state()).compactFocus,false,'Manual focus survives a reload')
  await enter()
  for(const p of [2,3,4,0])await adjust('Preset','ArrowRight',p,p===4?4:1)
  await back()
  await key('Space')
  await frames(50)
  await readyView()
  assert.equal((await state()).mode,'easy')
  await key('Escape')
  await enter()
  const paused=(await state()).ticks
  const switches=await watchDisplay(page,folder,'paused')
  for(const p of [4,3,2,1,0])await adjust('Preset','ArrowLeft',p,p===4?4:1)
  assert.equal((await state()).ticks,paused)
  await page.keyboard.down('ArrowDown')
  await frames(1)
  await page.keyboard.up('ArrowDown')
  await frames(2)
  await adjust('4x MSAA','ArrowRight',0,4,true)
  await verifyScaler(false)
  await adjust('4x MSAA','ArrowLeft',0,1)
  await verifyScaler(false)
  await key('ArrowDown')
  await adjust('Upscaling','ArrowRight',0,1)
  await verifyScaler(true,'Native anti-aliasing')
  await adjust('Upscaling','ArrowLeft',0,1)
  await verifyScaler(true)
  assert.equal((await state()).ticks,paused)
  await switches()
  await back()
  await select('Resume flight')
  await frames(45)
  const after=await shot('resumed')
  assert.equal(after.mode,'easy')
  assert.ok(after.ticks>paused)
  assert.equal(after.misses,0)
  assert.equal(after.guesses,0)
  assert.deepEqual(errors,[])
  writeFileSync(resolve(folder,'presets.json'),JSON.stringify(log,null,2))
  console.log('Presets, sampling and resumed flight passed',after.commit)
} finally {
  await browser.close()
  local?.server.close()
}
