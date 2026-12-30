// Start with a fresh player profile, then emulate controls saved before
// the Photo and map shortcuts were reserved. No campaign data is changed.
import assert from 'node:assert/strict'
import {resolve} from 'node:path'
import {chromium} from 'playwright'
import {serve} from '../site/serve.mjs'
import {controls,events} from './scenario.mjs'

const destination=process.argv[2]
const local=destination?null:await serve()
const browser=await chromium.launch({headless:true,channel:'chromium'})
try {
  const url=new URL(destination??local.url)
  url.search=new URLSearchParams({quality:'low',locale:'en-US'})
  const page=await browser.newPage({viewport:{width:960,height:720}})
  const errors=events(page)
  const {state,key,select,ready,shot}=controls(page,resolve(process.env.EVIDENCE_DIR??'builds/qa/keys-profile'))
  const wait=async(test,what)=>{
    const end=Date.now()+60000
    for(;;){
      const s=await state()
      if(test(s))return s
      assert.ok(Date.now()<end,'No '+what)
    }
  }
  const edit=async()=>{
    await select('Options')
    await select('Controls')
    await select('Edit bindings')
  }
  const bind=async(label,code)=>{
    await select(label)
    await key(code)
    assert.equal((await state()).selected,label)
  }
  await page.goto(url.href)
  await ready()
  await wait(s=>s.logbook,'fresh profile')
  await edit()
  await bind('Landing gear','i')
  await bind('Carrot missile','j')
  await bind('Drop orange','k')
  await key('Escape')
  // Use the game's own serialization, including its controller bindings.
  const settings=await page.evaluate(()=>Object.keys(localStorage).find(k=>k.endsWith('/settings')))
  assert.ok(settings,'No saved control map')
  const saved=()=>page.evaluate(k=>JSON.parse(localStorage.getItem(k)).controls,settings)
  await page.waitForFunction(k=>JSON.parse(localStorage.getItem(k)).controls?.includes('KeyK'),settings)
  const clean=await saved()
  for(const code of ['KeyI','KeyJ','KeyK'])assert.ok(clean.includes(code),code)
  await select('Edit bindings')
  await bind('Carrot missile','p')
  await shot('reserved-photo')
  await bind('Bank left','m')
  await shot('reserved-map')
  await key('Escape')
  assert.equal(await saved(),clean,'Reserved shortcut overwrote a binding')
  await page.evaluate(k=>{
    const options=JSON.parse(localStorage.getItem(k))
    options.controls=options.controls.replace('KeyJ','KeyP').replace('KeyK','KeyM')
    localStorage.setItem(k,JSON.stringify(options))
  },settings)
  await page.reload()
  await ready()
  await wait(s=>s.logbook,'migrated profile')
  await edit()
  await shot('restored')
  for(let i=0;i<3;i++)await key('Escape')
  const migrated=await saved()
  assert.match(migrated,/KeyI/)
  assert.doesNotMatch(migrated,/Key[PJMK]\b/)
  await select('Practice Range')
  await select('Begin practice')
  const before=await wait(s=>s.viewReady&&s.range&&s.lock>=1,'balloon lock')
  await key('v')
  await key('g')
  const after=await shot('release')
  assert.equal(after.page,'none')
  assert.equal(after.missiles,before.missiles-1)
  assert.equal(after.oranges,before.oranges-1)
  await key('i')
  assert.match((await state()).actions,/gear/)
  await key('p')
  assert.equal((await shot('photo')).mode,'photo')
  assert.deepEqual(errors,[])
  console.log('Repaired both saved shortcuts and retained landing gear on I',after.commit)
} finally {
  await browser.close()
  local?.server.close()
}
