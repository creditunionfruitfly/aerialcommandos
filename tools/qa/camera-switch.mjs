// A tap during the renderer's quality change must still select the next view.
// Drive the same tier selector used by Auto and the in-game Graphics menu.
import assert from 'node:assert/strict'
import {chromium} from 'playwright'
import {serve} from '../site/serve.mjs'
import {controls,events} from './scenario.mjs'
const remote=process.argv[2]
const local=remote?null:await serve()
const browser=await chromium.launch({channel:'chromium'})
try {
  const page=await browser.newPage({viewport:{width:960,height:540}})
  const errors=events(page)
  const {ready,key,state,frames}=controls(page,process.env.EVIDENCE_DIR??'builds/qa/camera-switch')
  await page.goto((remote??local.url)+'?quality=high')
  await ready()
  await key('Space')
  await frames(50)
  assert.match((await state()).camera,/Chase/)
  async function change(tier,input) {
    await page.evaluate(name=>{
      const list=document.getElementById('tier')
      list.value=name
      list.dispatchEvent(new Event('change'))
    },tier)
    await key(input)
    const tap=await state()
    const end=Date.now()+60000
    while(!(await state()).viewReady)assert.ok(Date.now()<end,'No flight view after switching to '+tier)
    await frames(42)
    const flight=await state()
    console.log(tier,'ready after tap',tap.viewReady,flight.ticks,flight.camera)
    assert.equal(await page.evaluate(()=>game.resolution.tier),tier)
    return {tap,flight}
  }
  for(const [tier,view] of [['medium',/Cockpit/],['low',/Pilot/],['high',/Chase/]]) {
    const {tap,flight}=await change(tier,'z')
    assert.equal(flight.page,'none')
    assert.match(flight.camera,view)
    assert.equal(flight.guesses,0)
    assert.ok(flight.ticks>tap.ticks)
  }
  const {tap,flight}=await change('medium','Escape')
  assert.equal(flight.page,'pause')
  assert.equal(flight.ticks,tap.ticks)
  assert.deepEqual(errors,[])
} finally {
  await browser.close()
  local?.server.close()
}
