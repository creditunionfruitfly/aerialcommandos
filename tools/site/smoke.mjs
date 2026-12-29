import assert from 'node:assert/strict'
import { chromium } from 'playwright'
import { hosting, serve } from './serve.mjs'

const local = process.argv[2] ? null : await serve()
const url = new URL(local?.url ?? process.argv[2])
const failures = []
let browser
try {
  assert.equal(url.pathname, hosting.base)
  browser = await chromium.launch({ channel: 'chromium' })
  const page = await browser.newPage()
  page.on('pageerror', error => failures.push(error.message))
  page.on('requestfailed', req => failures.push(req.url() + ' ' + req.failure()?.errorText))
  page.on('response', res => {
    const address = new URL(res.url())
    if (!['http:', 'https:'].includes(address.protocol)) return
    if (res.status() >= 400 || address.origin !== url.origin || !address.pathname.startsWith(url.pathname))
      failures.push(res.status() + ' ' + address.href)
  })
  await page.goto(url.href)
  await page.waitForFunction(() => window.game?.state === 'failed' ||
    (window.game?.state === 'playing' && game.frames >= 3 && document.querySelector('#cover').hidden),
    null, { timeout: 120000 })
  const status = await page.evaluate(() => ({ state: game.state, support: game.support, error: game.error }))
  if (status.state === 'playing') {
    assert.ok(await page.locator('#view').isVisible())
    await page.keyboard.press('Space')
    await page.waitForFunction(async () => {
      const { game: state } = await window.game.snapshot()
      return state.mode === 'easy' && state.ticks > 0 && state.speed_mps > 0
    }, null, { timeout: 30000 })
    const flight = await page.evaluate(() => window.game.snapshot())
    if (process.env.EXPECT_COMMIT) assert.equal(flight.game.commit, process.env.EXPECT_COMMIT)
    console.log('Easy flight', flight.game.commit, flight.game.position)
  } else {
    assert.equal(status.support?.ok, false, status.error)
    const message = await page.locator('#message').innerText()
    assert.equal(message, status.support.title)
    assert.match(message, /WebGPU.*(?:needs|no graphics adapter is available|graphics device did not start)/i)
    assert.ok(await page.locator('#steps li').count())
    console.log('WebGPU explanation', message)
  }
  // Even a browser that stops before the large download must be able to address the payload.
  for (const file of ['host.js', 'support.js', 'game.js', 'game.wasm', 'game.data']) {
    const response = await page.request.head(new URL(file, url).href)
    assert.equal(response.status(), 200, file)
    assert.ok(Number(response.headers()['content-length']) > 0, file + ' is empty')
    if (file === 'game.wasm') assert.match(response.headers()['content-type'], /application\/wasm/)
  }
  if (process.env.EVIDENCE_DIR) await page.screenshot({ path: process.env.EVIDENCE_DIR + '/flight.png' })
  assert.deepEqual(failures, [])
  console.log('Passed subfolder smoke test at', url.href)
} finally {
  await browser?.close()
  local?.server.closeAllConnections()
  local?.server.close()
}
