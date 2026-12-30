import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'
import { chromium } from 'playwright'
import { quickFlight } from '../qa/scenario.mjs'
import { hosting, serve } from './serve.mjs'
import sizes from '../../data/art/icon.json' with { type: 'json' }

const local = process.argv[2] ? null : await serve()
const url = new URL(local?.url ?? process.argv[2])
const failures = []
let browser
try {
  assert.equal(url.pathname, hosting.base)
  browser = await chromium.launch({ channel: 'chromium' })
  const page = await browser.newPage()
  page.on('request', request => {
    const path = new URL(request.url()).pathname
    if (/\/(bath-times-over|meanwhile-in-the-keys)\.(en\.vtt|mse\.json|mp4)$/.test(path))
      failures.push('Unexpected feature download at startup ' + path)
  })
  page.on('pageerror', error => failures.push(error.message))
  page.on('requestfailed', req => failures.push(req.url() + ' ' + req.failure()?.errorText))
  page.on('response', res => {
    const address = new URL(res.url())
    if (!['http:', 'https:'].includes(address.protocol)) return
    if (res.status() >= 400 || address.origin !== url.origin || !address.pathname.startsWith(url.pathname))
      failures.push(res.status() + ' ' + address.href)
  })
  await page.goto(url.href)
  // Chromium may skip the browser tab icon entirely on headless runners.
  // Decode the actual link, including on a machine with no graphics adapter.
  const icon = await page.locator('link[rel="icon"]').evaluate(async link => {
    const mark = new Image()
    mark.src = link.href
    await mark.decode()
    return [mark.src, mark.naturalWidth, mark.naturalHeight]
  })
  assert.deepEqual(icon, [new URL('pilot.png', url).href, sizes.faviconPixels, sizes.faviconPixels])
  await page.waitForFunction(() => window.game?.state === 'failed' ||
    (window.game?.state === 'playing' && game.frames >= 3 && document.querySelector('#cover').hidden),
    null, { timeout: 120000 })
  const status = await page.evaluate(() => ({ state: game.state, support: game.support, error: game.error }))
  if (status.state === 'playing') {
    assert.ok(await page.locator('#view').isVisible())
    const title = await page.evaluate(() => window.game.snapshot())
    assert.equal(title.game.page,'title')
    await quickFlight(page)
    const limit = Date.now()+30000
    let flight
    do {
      flight = await page.evaluate(() => window.game.snapshot())
      assert.ok(Date.now()<limit,'Easy did not reach flight, last page '+flight.game.page+', mode '+flight.game.mode+', tick '+flight.game.ticks)
    } while(flight.game.mode!=='easy'||!flight.game.ticks||!(flight.game.speed_mps>0))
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
  for (const file of ['host.js', 'support.js', 'browser.js', 'flight-size.js', 'flight.js', 'game.js', 'game.wasm', 'game.data']) {
    const response = await page.request.head(new URL(file, url).href)
    assert.equal(response.status(), 200, file)
    assert.ok(Number(response.headers()['content-length']) > 0, file + ' is empty')
    if (file === 'game.wasm') assert.match(response.headers()['content-type'], /application\/wasm/)
  }
  if (local) {
    const archive = new URL('game.data',url)
    const full = await fetch(archive)
    try {
      assert.equal(full.status,200)
      assert.equal(full.headers.get('transfer-encoding'),'chunked')
    } finally {await full.body?.cancel()}
    const part = await page.request.get(archive.href,{headers:{Range:'bytes=0-31'}})
    assert.equal(part.status(),206)
    assert.equal(part.headers()['content-length'],'32')
    assert.match(part.headers()['content-range'],/^bytes 0-31\/\d+$/)
  }
  const features = []
  if (JSON.parse(readFileSync('data/flags.json')).defaults.opening_film) features.push('bath-times-over')
  if (JSON.parse(readFileSync('data/film-release.json')).keys) features.push('meanwhile-in-the-keys')
  for (const stem of features) {
    // The title does not download the movie. Verify delivery and seeking
    // separately, including on a runner that cannot create a WebGPU device.
    const vtt = await page.request.get(new URL(stem + '.en.vtt', url).href)
    assert.equal(vtt.status(), 200)
    assert.match(vtt.headers()['content-type'], /text\/vtt/)
    assert.match(await vtt.text(), /^WEBVTT/)
    const index = await page.request.get(new URL(stem + '.mse.json', url).href)
    assert.equal(index.status(), 200)
    assert.deepEqual(await index.json(), JSON.parse(readFileSync('film/out/' + stem + '.mse.json')))
    const movie = await page.request.get(new URL(stem + '.mp4', url).href, { headers: { Range: 'bytes=0-31' } })
    assert.equal(movie.status(), 206)
    assert.match(movie.headers()['content-type'], /video\/mp4/)
    assert.match(movie.headers()['content-range'], /^bytes 0-31\/\d+$/)
    assert.equal((await movie.body()).toString('ascii',4,8),'ftyp')
  }
  if (process.env.EVIDENCE_DIR) await page.screenshot({ path: process.env.EVIDENCE_DIR + '/flight.png' })
  assert.deepEqual(failures, [])
  console.log('Passed subfolder smoke test at', url.href)
} finally {
  await browser?.close()
  local?.server.closeAllConnections()
  local?.server.close()
}
