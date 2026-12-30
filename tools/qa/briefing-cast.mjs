// Keep compositor capture and live canvas changes out of the timing pass.
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {chromium} from 'playwright'
import {campaignEvents,movieSize} from './interruptions.mjs'
import {controls} from './scenario.mjs'
import {serve} from '../site/serve.mjs'

const {web_visibility:survey}=JSON.parse(readFileSync('data/art/briefing.json'))
const normal={width:1280,height:720}
const wide={width:1280,height:512}
const outside=({width,height})=>width*survey.max_height>height*survey.max_width
assert.ok(outside(wide)&&!outside(normal))
const folder=process.env.EVIDENCE_DIR??'builds/qa/briefing-cast'
const local=process.argv[2]?null:await serve()
const url=process.argv[2]??local.url
const client=await chromium.launch({channel:'chromium'})
try{
  const page=await client.newPage({viewport:normal})
  const {errors,skipMovie}=campaignEvents(page,movieSize(),url)
  const {ready,select,state,shot,frames}=controls(page,folder)
  async function wait(label,match){
    const until=Date.now()+60000
    while(Date.now()<until){
      const s=await state()
      if(match(s))return s
      if(s.mode==='easy')break
    }
    await shot('unexpected')
    assert.fail('Expected '+label)
  }
  async function cast(name,expanded=false){
    await wait(name,s=>s.scene===name&&s.sceneSeconds>0)
    await frames(2)
    const s=await shot(name+(expanded?'-wide':''))
    const display=await page.evaluate(()=>game.resolution)
    assert.equal(display.mode,'auto')
    assert.equal(outside(display),expanded)
    assert.equal(s.scene,name)
    assert.equal(s.visibleTankers,Number(expanded))
    assert.equal(s.visibleAircraft,Number(expanded||name!=='B03_Name'))
    assert.ok(s.compactFocus)
    assert.ok(s.poseSpanBytes>0)
    assert.equal(s.misses,0)
    assert.equal(s.guesses,0)
    return s.poseSpanBytes
  }
  await page.goto(url)
  await ready()
  await wait('pilot',s=>s.logbook)
  await select('Campaign')
  await select('New Campaign')
  await wait('movie',s=>s.movie)
  await skipMovie('briefing check',async()=>{
    await page.keyboard.down('q')
    try{await wait('briefing',s=>s.mode==='briefing')}
    finally{await page.keyboard.up('q')}
    await page.locator('#opening-film').waitFor({state:'detached'})
    // Allow the matching 206 cancellation to reach Playwright during the
    // handoff, as in the aircraft campaign test.
    await frames(3)
  })
  const steps=await cast('B01_Step')
  const call=await cast('B02_Call')
  await page.setViewportSize(wide)
  const all=await cast('B02_Call',true)
  const restored=await cast('B03_Name',true)
  await page.setViewportSize(normal)
  const name=await cast('B03_Name')
  console.log('Pose spans in bytes',{steps,call,all,name})
  // The tanker sits inside the contiguous span between the lead and
  // Marmalade. Check its visibility separately above. A wide resize
  // restores both endpoints through the cut to the name tape.
  assert.equal(all,steps)
  assert.equal(restored,steps)
  assert.ok(call<all&&name<restored&&name<call)
  await wait('runway',s=>s.mode==='easy'&&s.viewReady)
  const s=await shot('runway')
  assert.ok(s.campaign&&s.grounded)
  assert.equal(s.visibleAircraft,1)
  assert.equal(s.visibleTankers,1)
  assert.equal(s.guesses,0)
  assert.equal(s.misses,0)
  assert.deepEqual(errors,[])
}finally{
  await client.close()
  local?.server.close()
}
