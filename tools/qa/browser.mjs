import { chromium } from 'playwright'
import { strict as assert } from 'node:assert'
import { serve } from '../site/serve.mjs'
import { events,fly } from './scenario.mjs'

const remote=process.argv[2]
const local=remote?null:await serve()
const browser=await chromium.launch({channel:'chromium'})
try {
  const page=await browser.newPage({viewport:{width:1280,height:720}})
  const failures=events(page)
  await page.goto(remote??local.url)
  await fly(page,process.env.EVIDENCE_DIR??'builds/qa/web',{menu:true,timing:true,landing:!!process.env.LAND})
  assert.deepEqual(failures,[])
} finally {
  await browser.close()
  local?.server.close()
}
