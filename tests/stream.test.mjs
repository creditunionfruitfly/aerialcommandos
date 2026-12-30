import {test} from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {createHash} from 'node:crypto'
import {fragment,loadMovie,stream} from '../src/film/segments.js'

const json=file=>JSON.parse(readFileSync(file))
const controls=json('data/cinema.json').stream

test('The browser indexes every byte of the reviewed media payload once',()=>{
  const file='film/out/bath-times-over.mse.json'
  const index=json(file)
  const release=json('data/film-release.json')
  assert.equal(createHash('sha256').update(readFileSync(file)).digest('hex'),release.index_sha256)
  assert.equal(index.sha256,release.sha256)
  assert.equal(index.duration,json('data/cinema.json').screen.seconds)
  assert.equal(Buffer.from(index.init,'base64').toString('ascii',4,8),'ftyp')
  let next=index.segments[0].offset
  for(const group of index.segments){
    const prefix=Buffer.from(group.header,'base64')
    assert.equal(group.offset,next)
    assert.equal(prefix.toString('ascii',4,8),'moof')
    assert.equal(prefix.toString('ascii',prefix.length-4),'mdat')
    const start=next
    for(const n of group.runs){
      assert.ok(Number.isSafeInteger(n)&&n!==0)
      next+=Math.abs(n)
    }
    assert.equal(prefix.readUInt32BE(prefix.length-8),next-start+8)
  }
  assert.equal(next,index.size)
})

const body=Uint8Array.of(10,11,30,20,40,41)
const group={offset:42,header:'AQI=',runs:[2,-1,1,-2]}
const index={sha256:'approved',size:54,duration:20,type:'video/mp4',init:'AwQ=',segments:[group,{...group,offset:48}]}
const plan={...controls,sha256:index.sha256}
const bytes=[1,2,10,11,20,30,40,41]
test('Pictures precede sound without changing packet bytes or order in either channel',()=>{
  assert.deepEqual([...fragment(group,body)],bytes)
  assert.throws(()=>fragment(group,body.subarray(1)),/Incomplete/)
})

function player(){
  const abort=new AbortController()
  const signal=abort.signal
  const movie=Object.assign(new EventTarget(),{currentTime:0})
  const calls=[],queue=new EventTarget(),ranges=[]
  const done=()=>queueMicrotask(()=>queue.dispatchEvent(new Event('updateend')))
  queue.buffered={length:0}
  queue.appendBuffer=part=>{calls.push([...part]);done()}
  const source={
    addSourceBuffer(type){assert.equal(type,index.type);return queue},
    endOfStream(){calls.push('end')}
  }
  const get=async(url,options)=>{
    assert.equal(options.signal,signal)
    if(url==='./bath-times-over.mse.json')return Response.json(index)
    assert.equal(url,'./bath-times-over.mp4')
    const spec=options.headers.Range
    ranges.push(spec)
    return new Response(body,{status:206,headers:{'Content-Range':'bytes '+spec.slice(6)+'/54'}})
  }
  return {movie,source,queue,ranges,abort,calls,get,run:(request=get)=>loadMovie(movie,source,plan,signal,request)}
}

test('The film starts at a keyframe and ends only after the final append',async()=>{
  const p=player()
  await p.run()
  assert.deepEqual(p.calls,[[3,4],bytes,bytes,'end'])
  assert.deepEqual(p.ranges,['bytes=42-47','bytes=48-53'])
  assert.equal(p.source.duration,index.duration)
})

test('The Keys edit has independent ranges and cannot reuse the opening index',async()=>{
  const p=player()
  const read=async(url,options)=>{
    if(url==='./meanwhile-in-the-keys.mse.json')return Response.json({...index,sha256:'keys-cut'})
    assert.equal(url,'./meanwhile-in-the-keys.mp4')
    return p.get('./bath-times-over.mp4',options)
  }
  const other={...plan,keys:true,sha256:'keys-cut'}
  await assert.rejects(loadMovie(p.movie,p.source,other,p.abort.signal,()=>Response.json(index)),/different cut/)
  assert.deepEqual(p.calls,[])
  await loadMovie(p.movie,p.source,other,p.abort.signal,read)
  assert.deepEqual(p.ranges,['bytes=42-47','bytes=48-53'])
  assert.equal(p.calls.at(-1),'end')
})

test('A stale index, missing range, wrong length or wrong offset cannot reach playback',async()=>{
  for(const response of [new Response(body),new Response(null,{status:416}),
    new Response(body,{status:206,headers:{'Content-Range':'bytes 41-46/54'}}),
    new Response(body.subarray(1),{status:206,headers:{'Content-Range':'bytes 42-47/54'}})]){
    const p=player()
    await assert.rejects(p.run((url,o)=>o.headers?response:p.get(url,o)),/range|Incomplete/)
    assert.deepEqual(p.calls,[[3,4]])
  }
  for(const response of [new Response(null,{status:404}),Response.json({...index,sha256:'earlier'})]){
    const p=player()
    await assert.rejects(p.run(()=>response),/index/)
    assert.deepEqual(p.calls,[])
  }
})

test('A stalled prompt reads ahead once and a skip ends the wait',async()=>{
  const p=player()
  p.queue.buffered={length:1,start:()=>0,end:()=>controls.ahead_s+1}
  const running=p.run()
  await new Promise(done=>setImmediate(done))
  assert.deepEqual(p.calls,[[3,4]])
  p.abort.abort()
  await assert.rejects(running,{name:'AbortError'})
  p.movie.dispatchEvent(new Event('timeupdate'))
  assert.deepEqual(p.ranges,[])
})

test('Trimming played frames finishes before the decoder receives another group',async()=>{
  const p=player()
  p.movie.currentTime=plan.keep_s+2
  p.queue.buffered={length:1,start:()=>0,end:()=>p.movie.currentTime+1}
  p.queue.remove=(start,end)=>{
    p.calls.push({start,end})
    p.queue.buffered.start=()=>end
    queueMicrotask(()=>p.queue.dispatchEvent(new Event('updateend')))
  }
  await p.run()
  assert.deepEqual(p.calls,[[3,4],{start:0,end:2},bytes,bytes,'end'])
})

test('Late reads, limited storage and rejected buffers never report a completed film',async()=>{
  const stopped=player()
  await assert.rejects(stopped.run(async(url,o)=>{
    const response=await stopped.get(url,o)
    if(o.headers)stopped.abort.abort()
    return response
  }),{name:'AbortError'})
  assert.deepEqual(stopped.calls,[[3,4]])
  const full=player()
  full.queue.appendBuffer=()=>{throw new DOMException('Full','QuotaExceededError')}
  await assert.rejects(full.run(),{name:'QuotaExceededError'})
  const rejected=player()
  rejected.queue.appendBuffer=()=>rejected.queue.dispatchEvent(new Event('error'))
  await assert.rejects(rejected.run(),/buffer/)
  assert.deepEqual(rejected.calls,[])
})

test('Only a supported browser gets a temporary source and closing it cancels setup',()=>{
  const movie={},revoked=[]
  let instance
  const web={location:{protocol:'https:'},MediaSource:class extends EventTarget{constructor(){super();instance=this}},
    URL:{createObjectURL:()=> 'blob:local',revokeObjectURL:url=>revoked.push(url)}}
  assert.equal(stream(movie,web,plan,assert.fail),null)
  web.ManagedMediaSource=web.MediaSource
  assert.equal(stream(movie,{...web,location:{protocol:'capy:'}},plan,assert.fail),null)
  const close=stream(movie,web,plan,assert.fail)
  assert.equal(movie.src,'blob:local')
  close()
  instance.dispatchEvent(new Event('sourceopen'))
  assert.deepEqual(revoked,['blob:local'])
})
