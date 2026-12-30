// Travel the entire Florida chart through player controls, once each way around
// the menu boundary. Use a disposable logbook even when testing the Mac build.
import assert from 'node:assert/strict'
import {mkdtempSync,readFileSync,rmSync,writeFileSync} from 'node:fs'
import {tmpdir} from 'node:os'
import {join,resolve} from 'node:path'
import {chromium,_electron} from 'playwright'
import {bankOverWater} from './sea.mjs'
import {detailPass} from './detail.mjs'
import {serve} from '../site/serve.mjs'
import {controls,events,testWindow} from './scenario.mjs'

const read=name=>JSON.parse(readFileSync('data/'+name+'.json'))
const {pois,theaters}=read('pois')
const home=theaters[0].center
const ports=[{id:'fort-loofah',...home},...pois]
const {approach_offset_m,arrival_height_m}=read('play').simulation
const {tick_hz,start_height_m,cruise_mps}=read('flight/easy')
const {route_tolerance_m,arrival_context_frames,warmup_frames,coastal_frames,coastal_starts}=read('measurement')
const measure=process.argv.includes('--coasts')
const turn=process.argv.includes('--glints')&&read('measurement').water_turn
const detail=process.argv.includes('--detail')&&read('measurement').scenery
if(turn)assert.ok(ports.some(p=>p.id===turn.start),'Unknown water start')
const {resident_regions,resident_theaters}=read('world/stream').lod
const limit=1+resident_regions+resident_theaters
const target=process.argv.slice(2).find(arg=>arg!=='--coasts'&&arg!=='--glints'&&arg!=='--detail')
const mac=target&&!target.startsWith('http')
const evidence=process.env.EVIDENCE_DIR??'builds/qa/chart'
const title='Capy Aerial Commandos'
const local=target?null:await serve()
const profile=mkdtempSync(join(tmpdir(),'capy-chart-'))
let client
try {
  const executablePath=mac?resolve('builds',target,title+'.app/Contents/MacOS',title):undefined
  client=mac?await _electron.launch({executablePath,args:['--user-data-dir='+profile,'--mute-audio']}):
    await chromium.launch({channel:'chromium'})
  const page=mac?await testWindow(client):await client.newPage({viewport:{width:1280,height:720}})
  const errors=events(page)
  const {ready,key,select,state,shot,frames,time}=controls(page,evidence)
  const requests=new Set(),ranges=new Map()
  let finished=0,peak=0
  page.on('request',req=>{
    if(!new URL(req.url()).pathname.endsWith('.pages'))return
    ranges.set(req,{range:req.headers().range,started:Date.now()})
    peak=Math.max(peak,ranges.size)
  })
  const end=req=>{
    const item=ranges.get(req)
    if(!item)return
    if(req.failure())console.error('Model request',req.url(),item.range,Date.now()-item.started,'ms',req.failure())
    ranges.delete(req)
    ++finished
  }
  page.on('requestfinished',end)
  page.on('requestfailed',end)
  page.on('response',r=>{
    const file=new URL(r.url()).pathname.split('/').at(-1)
    if(file.endsWith('.tile')&&r.ok())requests.add(file)
  })
  if(!mac)await page.goto(target??local.url)
  const start=await ready()
  const engine=mac?await client.evaluate(async({app})=>{
    const gpu=await app.getGPUInfo('complete')
    return {renderer:gpu.auxAttributes?.glRenderer,webgpu:app.getGPUFeatureStatus().webgpu,
      device:gpu.gpuDevice.find(item=>item.active)?.deviceString,electron:process.versions.electron}
  }):start.support?.adapter
  const wait=async (what,ok)=>{
    const until=Date.now()+90000
    while(Date.now()<until) {
      const f=await state()
      assert.equal(f.guesses,0,what)
      assert.equal(f.misses,0,f.lastMiss)
      assert.ok(f.resident<=limit,what+' exceeds the tile pool')
      if(ok(f))return f
      await frames(1)
    }
    await shot('stalled')
    assert.fail(what)
  }
  await wait('load logbook',s=>s.logbook)
  await key('Space')
  await wait('departure',s=>s.mode==='easy'&&s.viewReady)
  // Terrain decoding, mesh presentation and aircraft detail can finish on
  // separate frames. Let all three settle before moving the photo camera.
  const settled=async (p,still)=>{
    let clear=0,previous=-1
    return wait('terrain at '+p.id,s=>{
      assert.equal(s.ticks,still.ticks)
      clear=ranges.size||s.pending||s.activeTile||s.groundRevision!==previous?0:clear+1
      previous=s.groundRevision
      return clear>=arrival_context_frames
    })
  }
  const display=()=>page.evaluate(()=>{
    const {width,height}=document.getElementById('view')
    const {tier,mode}=game.resolution
    return {width,height,tier,mode}
  })
  const visits=[],coasts=[],passes=[]
  for(let step=1;step<=ports.length;step++) {
    const i=step%ports.length
    const p=ports[i]
    await key('m')
    const chart=await wait('chart at '+p.id,s=>s.page==='map')
    assert.equal(chart.selected,'Destination')
    await key('ArrowRight')
    const marker=await state()
    assert.equal(marker.destination,i)
    assert.equal(marker.chartID,p.id)
    assert.ok(Number.isFinite(marker.chartElevation_m)&&marker.chartElevation_m>=0)
    if(i===1||i===0)await shot('map-'+p.id)
    await select('Fly from here')
    const jet=await wait('launch at '+p.id,s=>s.mode==='easy'&&s.viewReady)
    assert.equal(jet.destination,i)
    assert.ok(!jet.campaign&&!jet.range&&!jet.grounded)
    assert.ok(jet.speed_mps>0)
    // Outside Fort Loofah an approach starts above the marker's terrain.
    // The projected east and north still come directly from the owner map.
    const expected=[p.east_m-home.east_m,i?marker.chartElevation_m+arrival_height_m:start_height_m,
      home.north_m-p.north_m+(i?approach_offset_m:0)-cruise_mps*jet.ticks/tick_hz]
    const error=Math.hypot(...jet.position.map((x,k)=>x-expected[k]))
    assert.ok(error<=route_tolerance_m,p.id+' start error '+error+' m')
    await key('p')
    const still=await wait('photo at '+p.id,s=>s.mode==='photo')
    await key('h')
    const stable=await settled(p,still)
    assert.ok(stable.viewReady,p.id)
    const before=await display()
    const f=await shot(p.id)
    const after=await display()
    assert.deepEqual(after,before,'Resolution changed during capture at '+p.id)
    assert.ok(f.viewReady&&(await state()).viewReady,p.id)
    assert.equal(f.groundRevision,stable.groundRevision)
    assert.equal(f.mode,'photo')
    assert.deepEqual(f.position,still.position)
    assert.equal(f.misses,0,f.lastMiss)
    assert.equal(f.guesses,0,p.id)
    visits.push({id:p.id,display:after,position:f.position,elevation_m:marker.chartElevation_m,error_m:error,resident:f.resident,
      accepted:f.acceptedTile,revision:f.tileRevision,ground:f.groundRevision})
    if(['fort-loofah','sunshine-skyway','orlando-lake-eola','tampa'].includes(p.id)) {
      // Move sideways by the chase distance so the aircraft no longer
      // covers the landmark. Keep the same lens, location and heading.
      const distance=Math.abs(f.photoEye[2]-f.position[2])
      await page.keyboard.down('d')
      try {
        await wait('clear view of '+p.id,s=>Math.abs(s.photoEye[0]-f.photoEye[0])>=distance)
      } finally {
        await page.keyboard.up('d')
      }
      await settled(p,still)
      const view=await shot(p.id+'-approach')
      assert.deepEqual(view.position,still.position)
      assert.equal(view.guesses,0)
    }
    await key('p')
    await wait('unfreeze '+p.id,s=>s.mode==='easy'&&s.ticks>still.ticks)
    if(turn&&p.id===turn.start)await bankOverWater(page,join(evidence,'glints'),turn,wait)
    const route=detail&&detail.routes.find(r=>r.id===p.id)
    if(route) {
      const restart=async()=>{
        await key('m')
        const same=await wait('repeat '+p.id,s=>s.page==='map')
        assert.equal(same.chartID,p.id)
        await select('Fly from here')
        await wait('return to '+p.id,s=>s.mode==='easy'&&s.viewReady)
        await key('p')
        await settled(p,await wait('freeze '+p.id,s=>s.mode==='photo'))
        await frames(warmup_frames)
        await key('p')
        await wait('resume '+p.id,s=>s.mode==='easy'&&s.viewReady)
      }
      assert.ok(requests.has(route.tile+'.tile'),'Missing survey '+route.tile)
      const pin=[p.east_m-home.east_m,home.north_m-p.north_m]
      passes.push(await detailPass(page,join(evidence,'detail',p.id),detail,route,pin,wait,restart))
    }
    if(measure&&coastal_starts.includes(p.id)) {
      await frames(warmup_frames)
      const from=await wait('ready over '+p.id,s=>s.viewReady&&s.mode==='easy')
      // No snapshots or screen copies during the timing window. This is
      // presentation cadence. Use ./dev measure for GPU timestamps.
      const {raw,...sample}=await time(coastal_frames,p.id)
      const to=await state()
      assert.equal(to.guesses,0)
      assert.equal(to.misses,0,to.lastMiss)
      assert.ok(to.ticks>from.ticks)
      coasts.push({id:p.id,from:from.position,to:to.position,fromTier:from.tier,toTier:to.tier,
        ...sample})
    }
  }
  await key('m')
  await key('ArrowLeft')
  assert.equal((await state()).destination,ports.length-1)
  await key('Escape')
  const result={commit:(await state()).commit,engine,modelRequests:{finished,peak,fetching:ranges.size},visits,requests:[...requests].sort(),errors,coasts}
  if(detail) {
    assert.deepEqual(passes.map(p=>p.id).sort(),detail.routes.map(p=>p.id).sort())
    result.detail=passes
  }
  writeFileSync(join(evidence,'summary.json'),JSON.stringify(result,null,2)+'\n')
  for(const tile of ['skyway','lake-eola','tampa'])
    assert.ok(requests.has(tile+'.tile'),'Missing survey '+tile)
  if(measure)assert.deepEqual(coasts.map(c=>c.id).sort(),coastal_starts.toSorted())
  assert.deepEqual(errors,[])
  console.log(visits.length,'starts, max error',Math.max(...visits.map(v=>v.error_m)).toFixed(2),
    'm,',requests.size,'tile files, peak residency',Math.max(...visits.map(v=>v.resident)))
} finally {
  await client?.close()
  local?.server.close()
  rmSync(profile,{recursive:true,force:true})
}
