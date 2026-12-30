import {test} from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {instrument} from '../tools/qa/briefing-local.mjs'
import {displayStamp,flightSize} from '../src/platform/flight-size.mjs'
import {TIERS,tuner,pickQuality} from '../host/web/support.js'

const {web_auto:config}=JSON.parse(readFileSync('data/presets.json'))
test('Auto begins on Performance lighting and leaves explicit and scripted choices alone',()=>{
  const size=flightSize(config,tuner)
  for(const name of Object.keys(TIERS)){
    const {preset:auto}=size.automatic({preset:name})
    assert.equal(auto,'low')
    assert.deepEqual(pickQuality({auto}),{mode:'auto',tier:'low'})
    assert.deepEqual(pickQuality({auto,smoke:true}),{mode:'fixed',tier:'high'})
    for(const tier of Object.keys(TIERS)){
      const manual={mode:'manual',tier}
      assert.deepEqual(pickQuality({auto,stored:tier}),manual)
      assert.deepEqual(pickQuality({auto,query:tier}),manual)
    }
    const menu=size.profile(false,TIERS)
    assert.ok(menu.pixels<=TIERS[name].pixels)
    assert.ok(size.profile(true,TIERS).pixels<=menu.pixels)
  }
})

test('Only sustained late draws lower the live pixel budget, never settings or menu clarity',()=>{
  const size=flightSize(config,tier=>tuner(tier,{warm:0,count:4}))
  size.automatic({preset:'high'})
  const pixels=()=>size.profile(true,TIERS).pixels
  const menu=size.profile(false,TIERS)
  assert.equal(pixels(),config.pixels.high)
  let time=0
  const frame=(ms)=>size.sample(time+=ms)
  frame(16)
  for(let i=0;i<30;i++) {
    size.sample(undefined)
    frame(70)
  }
  assert.equal(pixels(),config.pixels.high)
  for(let i=0;i<4;i++)assert.equal(frame(40),i===3)
  assert.equal(pixels(),config.pixels.medium)
  for(let i=0;i<12;i++)frame(40)
  assert.equal(pixels(),config.pixels.low)
  for(let i=0;i<12;i++)frame(16)
  assert.equal(pixels(),config.pixels.low)
  assert.deepEqual(size.profile(false,TIERS),menu)
  size.reset()
  assert.equal(pixels(),config.pixels.high)
})

test('Auto judges displayed intervals even when CPU work alternates between draws',()=>{
  const auto=flightSize(config,tuner)
  auto.automatic({preset:'high'})
  const clock={currentTime:0}
  assert.equal(displayStamp(true,clock),0)
  assert.equal(displayStamp(false,clock),undefined)
  assert.ok(Number.isFinite(displayStamp(true,{currentTime:null})))
  const late=tuner('high')
  let previous,drops=0
  for(let i=0;i<270;i++){
    clock.currentTime=i*1000/60
    const finish=clock.currentTime+(i%2===0?1:12)
    if(i&&late.frame(finish-previous))drops++
    previous=finish
    assert.equal(auto.sample(displayStamp(true,clock)),false)
  }
  assert.ok(drops>0)
  assert.equal(auto.profile(true,TIERS).pixels,config.pixels.high)
  for(let i=0;i<300;i++){
    clock.currentTime+=1000/30
    auto.sample(displayStamp(true,clock))
  }
  assert.ok(auto.profile(true,TIERS).pixels<config.pixels.high)
})

test('Installed browser measurements use a separate document with embedded timing code',()=>{
  const base=readFileSync('host/web/index.html','utf8')
  const settings={probeMs:150,flightMs:6000}
  const page=instrument(base,settings)
  assert.ok(page.includes('async function record('))
  assert.ok(page.includes('function report('))
  assert.ok(page.includes(JSON.stringify(settings)))
  assert.equal(page.slice(0,base.indexOf('</body>')),base.slice(0,base.indexOf('</body>')))
  assert.equal(page.match(/<\/body>/g).length,1)
  assert.throws(()=>instrument('',settings),/body/)
  assert.throws(()=>instrument(base,{...settings,probeMs:0}),/timing/)
})
