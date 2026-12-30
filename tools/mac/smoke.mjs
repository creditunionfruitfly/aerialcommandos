import assert from 'node:assert/strict'
import { resolve, join } from 'node:path'
import { mkdtempSync,rmSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { quickFlight, testWindow } from '../qa/scenario.mjs'
import { _electron } from 'playwright'

const milestone = process.argv[2] ?? 'local'
const appName = 'Capy Aerial Commandos'
const program = resolve('builds', milestone, appName + '.app/Contents/MacOS', appName)
const profile=mkdtempSync(join(tmpdir(),'capy-smoke-'))
const app = await _electron.launch({ executablePath:program, args:['--user-data-dir='+profile,'--mute-audio'] })
try {
  const page = await testWindow(app)
  const failures = []
  page.on('pageerror', error => failures.push(error.message))
  page.on('requestfailed', request => failures.push(request.url() + ' ' + request.failure()?.errorText))
  page.on('console', message => {
    if (['warning','error'].includes(message.type())) console.log(message.text().slice(0,512))
  })
  await page.waitForFunction(() => ['failed','playing'].includes(window.game?.state), null, {timeout:90000})
  const startup = await page.evaluate(() => ({status:game.state,error:game.error, secure:isSecureContext,
    paths:performance.getEntriesByType('resource').map(item=>item.name)}))
  console.log(startup.status,startup.error,startup.paths.length)
  assert.ok(startup.secure)
  assert.ok(startup.paths.every(url=>/^(?:capy|data|blob):/.test(url)))
  assert.equal(startup.status,'playing')
  // The loading cover can outlive the first few submissions while clouds
  // finish. Capture the actual menu after the GPU has presented it.
  await page.locator('#cover').waitFor({state:'hidden',timeout:90000})
  const title = await page.evaluate(()=>game.snapshot())
  assert.equal(title.game.mode,'title')
  assert.equal(title.game.page,'title')
  assert.equal(await page.locator('#quality').isVisible(),false)
  const version=await page.evaluate(async()=>(await fetch('./version.json')).json())
  assert.equal(version.commit,title.game.commit,'The app and HUD must agree on the build')
  assert.equal(version.milestone,process.env.EXPECTED_MILESTONE??milestone)
  console.log('Title playback',title.game.sound)
  if(process.env.EVIDENCE_DIR) await page.screenshot({path:resolve(process.env.EVIDENCE_DIR,'app-title.png')})
  await quickFlight(page)
  let flight
  const end=Date.now()+60000
  do {
    flight=await page.evaluate(()=>game.snapshot())
    assert.ok(Date.now()<end,'Flight timed out')
  } while (flight.game.ticks<=60)
  assert.equal(flight.game.mode,'easy')
  console.log('Flight',flight.game.commit,flight.game.position)
  if(process.env.EVIDENCE_DIR) await page.screenshot({path:resolve(process.env.EVIDENCE_DIR,'app-flight.png')})
  assert.deepEqual(failures,[])
} finally {
  await app.close()
  rmSync(profile,{recursive:true,force:true})
}
