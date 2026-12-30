import {test} from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {media,interval} from '../tools/mac/range.cjs'
import {EventEmitter} from 'node:events'
import {events,sampleDisplay,startupSettled} from '../tools/qa/scenario.mjs'
import {campaignEvents,movieSize} from '../tools/qa/interruptions.mjs'
import {report} from '../tools/qa/briefing.mjs'
import {checkVoices} from '../tools/qa/listen.mjs'

test('Campaign audio pairs each distinct voice with the right speaker and caption',()=>{
  const line=JSON.parse(readFileSync('data/strings.json'))['m02.tail']
  const caption=line.speaker+': '+line.caption
  const valid={heard:[line.file,'fx/gear'],words:[caption,'[click]'],skips:0}
  checkVoices(valid)
  assert.throws(()=>checkVoices({...valid,words:['Commando: '+line.caption]}),/Missing caption/)
  assert.throws(()=>checkVoices({...valid,heard:[]}),/without a matching voice/)
  assert.throws(()=>checkVoices({...valid,heard:['vo/unknown']}),/Unknown voice/)
  assert.throws(()=>checkVoices({...valid,skips:1}),/skipped/)
})

test('Briefing report retains preparation cost and time from the initial command',()=>{
  const {groups,firstPoseMs,firstMotionMs}=report({
    rows:[[0,0,'menu'],[500,4,'opening'],[1500,5,'preflight'],[1520,6,'B01_Step'],[1540,7,'B02_Call'],[1560,8,'easy']],
    states:[{at:520,label:'preflight',seconds:0},{at:1510,label:'B01_Step',seconds:.01}]
  })
  assert.equal(firstPoseMs,520)
  assert.equal(firstMotionMs,1510)
  assert.equal(groups.preflight.max,1000)
  assert.equal(groups.briefing.fps,50)
  assert.equal(groups.briefingTotal.max,1000)
  assert.equal(groups.briefingTotal.seconds,1.04)
  assert.equal(groups.briefingTotal.frames,3)
  assert.equal(groups.easy.frames,1)
})

test('The pilot waits through cloud preparation even if frames have been submitted',()=>{
  const cover={hidden:false}
  const surface={document:{getElementById:id=>id==='cover'?cover:null}}
  assert.equal(startupSettled(surface),false)
  surface.game={state:'playing',frames:180}
  assert.equal(startupSettled(surface),false)
  cover.hidden=true
  assert.equal(startupSettled(surface),true)
  cover.hidden=false
  surface.game={state:'failed',frames:0}
  assert.equal(startupSettled(surface),true)
})

test('Display cadence and submitted game frames share one timing window',async()=>{
  let index=0,t=0
  const game={frames:10}
  const sample=await sampleDisplay(100,{game,requestAnimationFrame(done){
    if(index%2===0)game.frames++
    t+=index++
    done(t)
  }})
  assert.equal(sample.frames,50)
  assert.deepEqual(sample.raw,Array.from({length:100},(_,i)=>i+1))
  assert.equal(sample.median,50.5)
  assert.equal(sample.p95,95)
  assert.equal(sample.p99,99)
  assert.equal(sample.fps,19.8)
  assert.equal(sample.elapsedMs,5050)
  assert.equal(sample.submitted_fps,9.9)
})

test('The Mac player streams exactly the requested texture pages and film seeks', async()=>{
  const file='data/hosting.json'
  const data=readFileSync(file)
  const request=(range,method='GET')=>media(file,new Request('capy://game/aerialcommandos/test',{method,headers:range?{range}:{}}))
  for (const [range,start,end] of [['bytes=1-12',1,12],['bytes=21-',21,data.length-1],
    ['bytes=-13',data.length-13,data.length-1],['bytes=0-999999',0,data.length-1]]) {
    const response=await request(range)
    assert.equal(response.status,206)
    assert.equal(response.headers.get('Content-Range'),'bytes '+start+'-'+end+'/'+data.length)
    assert.deepEqual(Buffer.from(await response.arrayBuffer()), data.subarray(start,end+1))
  }
  for(const spec of ['bytes=-','bytes=8-3','bytes=0-1,4-8','bytes=-0','bytes=999999-','units=0-1']) {
    assert.equal(interval(spec,data.length),null)
    assert.equal((await request(spec)).status,416)
  }
  const response=await request('', 'HEAD')
  assert.equal(response.status,200)
  assert.equal(response.headers.get('Content-Length'),String(data.length))
  assert.equal(response.body,null)
  assert.deepEqual(Buffer.from(await (await request()).arrayBuffer()),data)
})

test('Only the exact Mac movie read interrupted by the current skip or decoder exercise may abort',async()=>{
  const page=new EventEmitter()
  const movie='capy://game/aerialcommandos/bath-times-over.mp4'
  const aborted='net::ERR_ABORTED'
  const strict=events(page) // Full playback uses this unqualified observer.
  const {errors,interrupt,expectRetry}=campaignEvents(page,100)
  function read({url=movie,status=206,range='bytes=5-',type='media',error=aborted}={}) {
    const request={url:()=>url,method:()=>'GET',resourceType:()=>type,headers:()=>({range}),
      failure:()=>({errorText:error})}
    page.emit('request',request)
    page.emit('response',{request:()=>request,url:()=>url,status:()=>status,
      headers:()=>({'content-range':range==='bytes=0-'?'bytes 0-99/100':'bytes 5-99/100'})})
    return ()=>page.emit('requestfailed',request)
  }
  for(const reason of ['campaign skip','forced decoder failure','Extras skip']){
    const abort=read()
    await interrupt(reason,abort)
  }
  assert.deepEqual(errors,[])
  assert.deepEqual(strict,Array(3).fill([movie,aborted]))
  read()() // Abort during ordinary playback.
  const duplicate=read()
  await interrupt('skip',()=>{duplicate();duplicate()})
  await interrupt('skip',()=>read()()) // New request during teardown.
  const late=read()
  await interrupt('skip',()=>{})
  late()
  assert.deepEqual(errors,Array(4).fill([movie,aborted]))
  for(const options of [{status:200},{range:'bytes=6-'},{type:'fetch'},
    {url:movie+'.other'},{error:'net::ERR_FAILED'},{status:416}]){
    const before=errors.length
    await interrupt('skip',read(options))
    const failure=[options.url??movie,options.error??aborted]
    assert.deepEqual(errors.slice(before),options.status===416?[[416,movie],failure]:[failure])
  }
  const retry=expectRetry()
  assert.equal(retry.url,movie+'?retry=1')
  const initial='bytes=0-'
  read({url:movie,range:initial})
  assert.equal(retry.range,undefined)
  const early=read({url:retry.url,range:initial})
  assert.equal(retry.range,initial)
  early() // A real abort on replay, before the next interruption, stays fatal.
  assert.deepEqual(errors.at(-1),[retry.url,aborted])
})

test('Web campaign skips keep the request that predates the hold, even while awaiting headers',async()=>{
  const page=new EventEmitter()
  const root='https://example.invalid/aerialcommandos/?quality=low'
  const movie='https://example.invalid/aerialcommandos/bath-times-over.mp4'
  const bytes=movieSize()
  assert.ok(bytes>0)
  const {errors,skipMovie}=campaignEvents(page,bytes,root)
  let badge='Skip   97%'
  page.locator=selector=>{
    assert.equal(selector,'#film-skip')
    return {elementHandle:async()=>({evaluate:f=>f({textContent:badge}),dispose:()=>{}})}
  }
  const request={url:()=>movie,method:()=>'GET',resourceType:()=>'media',
    headers:()=>({range:'bytes=0-'}),failure:()=>({errorText:'net::ERR_ABORTED'})}
  const response={request:()=>request,status:()=>206,
    headers:()=>({'content-range':'bytes 0-'+(bytes-1)+'/'+bytes})}
  page.emit('request',request)
  await skipMovie('aircraft skip',()=>{
    page.emit('response',response)
    page.emit('requestfailed',request)
  })
  assert.deepEqual(errors,[])
  page.emit('request',request)
  await skipMovie('Sim skip',()=>page.emit('requestfailed',request))
  assert.deepEqual(errors,[[movie,'net::ERR_ABORTED']]) // No verified range.
  badge='Skip   6%'
  await assert.rejects(skipMovie('partial skip',()=>{}),/partial hold/)
})

test('A confirmed skip waits for its exact pending read to finish or abort after keyup',async()=>{
  const page=new EventEmitter()
  const root='https://example.invalid/aerialcommandos/'
  const movie=root+'bath-times-over.mp4'
  const {errors,skipMovie}=campaignEvents(page,100,root)
  let connected=false
  page.locator=()=>({elementHandle:async()=>({
    evaluate:f=>f({textContent:'Skip   99%',isConnected:connected}),
    dispose:()=>{}
  })})
  const read=errorText=>{
    const request={url:()=>movie,method:()=>'GET',resourceType:()=>'media',
      headers:()=>({range:'bytes=0-'}),failure:()=>({errorText})}
    page.emit('request',request)
    page.emit('response',{request:()=>request,status:()=>206,
      headers:()=>({'content-range':'bytes 0-99/100'})})
    return request
  }
  const listeners=()=>['requestfailed','requestfinished'].map(event=>page.listenerCount(event))
  const initial=listeners()
  for(const result of ['requestfailed','requestfinished']){
    const media=read('net::ERR_ABORTED')
    let delivered=false
    await skipMovie('Sim skip',()=>setImmediate(()=>{
      page.emit('requestfinished',{url:()=>root+'other.bin'}) // Another resource must not release the wait.
      setImmediate(()=>{
        delivered=true
        page.emit(result,media)
      })
    }))
    assert.equal(delivered,true)
    assert.deepEqual(listeners(),initial)
    assert.deepEqual(errors,[])
  }
  const failure=read('net::ERR_CONNECTION_RESET')
  await skipMovie('broken transfer',()=>setImmediate(()=>page.emit('requestfailed',failure)))
  assert.deepEqual(errors,[[movie,'net::ERR_CONNECTION_RESET']])
  connected=true
  await assert.rejects(skipMovie('badge still attached',()=>{}),/still attached/)
})
