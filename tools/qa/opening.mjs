// Watch a normal New Campaign all the way to the runway. Never seek, inject
// frames, or accelerate the game. The separate campaign test covers skipping.
import assert from 'node:assert/strict'
import {mkdtempSync,readFileSync,rmSync,writeFileSync} from 'node:fs'
import {join,resolve} from 'node:path'
import {tmpdir} from 'node:os'
import {chromium,firefox,webkit,_electron} from 'playwright'
import {serve} from '../site/serve.mjs'
import {controls,events,testWindow} from './scenario.mjs'
import {record,report,checkFilm} from './briefing.mjs'

const target=process.argv[2]
const mac=target&&!target.startsWith('http')
const local=target?null:await serve()
const folder=process.env.EVIDENCE_DIR??'builds/qa/opening'
const film=JSON.parse(readFileSync('data/art/opening.json'))
const {movie_lost_fraction:lossLimit,briefing_probe_ms:probeMs,runway_sample_ms:flightMs}=JSON.parse(readFileSync('data/measurement.json'))
const engine=process.env.BROWSER??'chromium'
const words=readFileSync('film/out/bath-times-over.en.vtt','utf8').trim().replaceAll('\r','')
  .split(/\n\n+/).slice(1).map(cue=>cue.split('\n').slice(1).join('\n'))
const profile=mkdtempSync(join(tmpdir(),'capy-screen-'))
const title='Capy Aerial Commandos'
let client
try {
  const executablePath=mac?resolve('builds',target,title+'.app/Contents/MacOS',title):undefined
  client=mac?await _electron.launch({executablePath,args:['--user-data-dir='+profile,'--mute-audio'],timeout:90000})
            :await ({chromium,firefox,webkit})[engine].launch({
              headless:process.env.VISIBLE_QA!=='1',...(engine==='chromium'?{channel:'chromium'}:{})
            })
  const page=mac?await testWindow(client):await client.newPage({viewport:{width:1440,height:900},deviceScaleFactor:2})
  const errors=events(page)
  const ranges=[]
  page.on('response',response=>{
    if(!response.url().endsWith('/bath-times-over.mp4'))return
    const headers=response.headers()
    ranges.push([response.status(),headers['content-range']])
  })
  const {ready,select,state,shot,key}=controls(page,folder)
  const wait=async (name,match)=>{
    const until=Date.now()+60000
    while(Date.now()<until) {
      const s=await state()
      if(match(s))return s
    }
    await shot('stalled')
    assert.fail('Expected '+name)
  }
  if(!mac){
    await page.goto(target??local.url)
    await page.waitForFunction(()=>game.state==='failed'||game.state==='playing',null,{timeout:360000})
  }
  await ready()
  const start=await wait('title and logbook',s=>s.page==='title'&&s.logbook)
  assert.ok(start.filmReady,'The opening is not enabled in this build')
  assert.equal(start.savedCampaign,false)
  assert.equal(await page.locator('#opening-film').count(),0)
  await select('Campaign')
  assert.equal((await state()).selected,'New Campaign')
  const trace=page.evaluate(record,{probeMs,flightMs})
  trace.catch(()=>{}) // A playback assertion can close the page before the await below.
  await key('Enter')
  const first=await wait('decoder',s=>s.mode==='opening'||s.mode==='briefing')
  assert.ok(first.movie,'New Campaign went straight to the briefing without the movie')
  const reason=await page.waitForFunction(()=>{
    const movie=document.getElementById('opening-film')
    if(!movie||movie.error)return 'unavailable'
    const button=document.querySelector('#film-leader button')
    if(button&&!button.hidden)return 'gesture'
    if(!movie.paused)return 'playing'
  },null,{timeout:60000})
  const startup=await reason.jsonValue()
  assert.notEqual(startup,'unavailable','The actual player could not open the movie')
  if(startup==='gesture'){
    const button=page.locator('#film-leader button')
    assert.ok(await button.isVisible())
    assert.ok(await button.evaluate(el=>el===document.activeElement))
    await page.keyboard.press('Enter')
  }
  // Cues are the ones the actual media element showed, including the first
  // cue if decoding started before the observer was attached.
  const observed=await page.evaluate(async seconds=>{
    const movie=document.getElementById('opening-film')
    const text=movie.textTracks[0]
    const presented=new Set()
    const read=()=>{for(const cue of text.activeCues??[])presented.add(cue.text)}
    read()
    text.addEventListener('cuechange',read)
    const stats={captionMode:text.mode,language:text.language,volume:movie.volume,muted:movie.muted,
      indexed:movie.currentSrc.startsWith('blob:'),
      ua:navigator.userAgent}
    const finish=new Promise((resolve,reject)=>{
      const timeout=setTimeout(()=>reject(Error('Movie did not finish')), (seconds+60)*1000)
      movie.addEventListener('error',()=>reject(Error(movie.error?.message??'Decoder error')),{once:true})
      movie.addEventListener('ended',()=>{
        clearTimeout(timeout)
        const q=movie.getVideoPlaybackQuality()
        resolve({...stats,presented:[...presented],size:[movie.videoWidth,movie.videoHeight],
          position:movie.currentTime,duration:movie.duration,total:q.totalVideoFrames,dropped:q.droppedVideoFrames})
      },{once:true})
    })
    return await finish
  },film.end/film.fps)
  const handoff=await wait('boarding after the final title',s=>s.mode==='briefing'&&s.sceneSeconds>0)
  assert.equal(await page.locator('#opening-film, #film-skip, #film-leader').count(),0)
  // Encoding a Retina screenshot here cost 550 ms of the first spoken line.
  // Record the state now. A separate campaign run captures the moving shots.
  writeFileSync(join(folder,'handoff.json'),JSON.stringify(handoff,null,2))
  const samples=await trace
  const summary=report(samples)
  observed.startup=startup
  observed.commit=start.commit
  observed.stalls=samples.media.filter(e=>e.kind==='waiting').map(e=>e.seconds)
  observed.film=summary.film
  observed.viewport=samples.viewport
  observed.ranges=ranges
  writeFileSync(join(folder,'briefing.json'),JSON.stringify({summary,...samples}))
  writeFileSync(join(folder,'screening.json'),JSON.stringify(observed,null,2))
  console.log(start.commit,observed.size,observed.duration,'seconds',observed.presented.length,'captions',
    observed.total,'frames',observed.dropped,'dropped',observed.stalls.length,'buffer waits')
  console.log('Opening and handoff',summary.film)
  checkFilm(summary.film,'ended')
  assert.equal(observed.captionMode,'showing')
  assert.equal(observed.language,'en')
  assert.ok(observed.volume>0&&!observed.muted,'The opening was silent in the player')
  assert.ok(observed.total>0&&observed.dropped>=0,'No video frame counters')
  assert.ok(observed.dropped<=observed.total*lossLimit,'Excessive dropped frames during the movie')
  assert.deepEqual(observed.size,film.delivery)
  assert.ok(Math.abs(observed.position-film.end/film.fps)<1/film.fps)
  assert.deepEqual(observed.presented,words)
  const supportsIndex=await page.evaluate(()=>Boolean(window.ManagedMediaSource&&window.MediaSource))
  if(!mac&&supportsIndex){
    assert.ok(observed.indexed,'Unexpected fallback from indexed playback')
    const {size,segments}=JSON.parse(readFileSync('film/out/bath-times-over.mse.json'))
    const expected=segments.map(({offset},i)=>{
      const end=(segments[i+1]?.offset??size)-1
      return [206,'bytes '+offset+'-'+end+'/'+size]
    })
    assert.deepEqual(ranges,expected,'The streaming player must read the payload in order, once')
  }
  const flight=await wait('Wet Feet',s=>s.mode==='easy'&&s.viewReady)
  assert.ok(flight.campaign&&flight.grounded)
  assert.equal(flight.guesses,0)
  await shot('ready')
  assert.deepEqual(errors,[])
} finally {
  if(mac)await client?.evaluate(({dialog})=>{dialog.showMessageBoxSync=()=>1}).catch(()=>{})
  await client?.close()
  rmSync(profile,{recursive:true,force:true})
  local?.server.closeAllConnections()
  local?.server.close()
}
