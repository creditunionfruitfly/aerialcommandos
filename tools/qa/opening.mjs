// Watch a normal New Campaign all the way to the runway. Never seek, inject
// frames, or accelerate the game. The separate campaign test covers skipping.
import assert from 'node:assert/strict'
import {mkdtempSync,readFileSync,rmSync,writeFileSync} from 'node:fs'
import {join,resolve} from 'node:path'
import {tmpdir} from 'node:os'
import {chromium,_electron} from 'playwright'
import {serve} from '../site/serve.mjs'
import {controls,events,testWindow} from './scenario.mjs'

const target=process.argv[2]
const mac=target&&!target.startsWith('http')
const local=target?null:await serve()
const folder=process.env.EVIDENCE_DIR??'builds/qa/opening'
const film=JSON.parse(readFileSync('data/art/opening.json'))
const words=readFileSync('film/out/bath-times-over.en.vtt','utf8').trim().replaceAll('\r','')
  .split(/\n\n+/).slice(1).map(cue=>cue.split('\n').slice(1).join('\n'))
const profile=mkdtempSync(join(tmpdir(),'capy-screen-'))
const title='Capy Aerial Commandos'
let client
try {
  const executablePath=mac?resolve('builds',target,title+'.app/Contents/MacOS',title):undefined
  client=mac?await _electron.launch({executablePath,args:['--user-data-dir='+profile,'--mute-audio'],timeout:90000})
            :await chromium.launch({channel:'chromium'})
  const page=mac?await testWindow(client):await client.newPage({viewport:{width:1280,height:720}})
  const errors=events(page)
  const {ready,select,state,shot}=controls(page,folder)
  const wait=async (name,match)=>{
    const until=Date.now()+60000
    while(Date.now()<until) {
      const s=await state()
      if(match(s))return s
    }
    await shot('stalled')
    assert.fail('Expected '+name)
  }
  if(!mac)await page.goto(target??local.url)
  await ready()
  const start=await wait('title and logbook',s=>s.page==='title'&&s.logbook)
  assert.ok(start.filmReady,'The opening is not enabled in this build')
  assert.equal(start.savedCampaign,false)
  assert.equal(await page.locator('#opening-film').count(),0)
  await select('Campaign')
  await select('New Campaign')
  await wait('decoder',s=>s.mode==='opening'&&s.movie)
  // Cues are the ones the actual media element showed, including the first
  // cue if decoding started before the observer was attached.
  const observed=await page.evaluate(async seconds=>{
    const movie=document.getElementById('opening-film')
    const text=movie.textTracks[0]
    const presented=new Set()
    const read=()=>{for(const cue of text.activeCues??[])presented.add(cue.text)}
    read()
    text.addEventListener('cuechange',read)
    const stats={captionMode:text.mode,language:text.language,volume:movie.volume,stalls:[]}
    movie.addEventListener('waiting',()=>stats.stalls.push(movie.currentTime))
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
  writeFileSync(join(folder,'screening.json'),JSON.stringify(observed,null,2))
  console.log(start.commit,observed.size,observed.duration,'seconds',observed.presented.length,'captions',
    observed.total,'frames',observed.dropped,'dropped',observed.stalls.length,'buffer waits')
  assert.equal(observed.captionMode,'showing')
  assert.equal(observed.language,'en')
  assert.ok(observed.volume>0)
  assert.deepEqual(observed.size,film.delivery)
  assert.ok(Math.abs(observed.position-film.end/film.fps)<1/film.fps)
  assert.deepEqual(observed.presented,words)
  await wait('boarding after the final title',s=>s.mode==='briefing'&&s.sceneSeconds>0)
  assert.equal(await page.locator('#opening-film, #film-skip').count(),0)
  await shot('handoff')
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
