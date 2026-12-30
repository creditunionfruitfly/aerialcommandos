import {test} from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {createHash} from 'node:crypto'
import {runInNewContext} from 'node:vm'
import {record,report,checkFilm} from '../tools/qa/briefing.mjs'
import {FilmScreen} from '../src/film/video.mjs'
import {sets,tracks,captions,speech,edit} from '../tools/film/cut.mjs'

const read=path=>readFileSync(path,'utf8')
const json=path=>JSON.parse(read(path))
const timeline=json('data/art/opening-tracks.json')
const stage=json('data/art/previs.json')
const screen=json('data/cinema.json').screen

test('The full film fits the playtest transfer budget at the delivery bitrate',()=>{
  const plan=json('data/art/opening.json')
  const delivery=json('data/delivery.json')
  assert.deepEqual(plan.delivery,[screen.width,screen.height])
  assert.equal(plan.end/plan.fps,screen.seconds)
  assert.ok(delivery.video_kbps<=delivery.max_kbps)
  assert.ok((delivery.video_kbps+delivery.audio_kbps)*1000*screen.seconds/8<delivery.maximum_bytes)
  assert.ok(screen.seconds-screen.title_s<=delivery.proof_seconds)
  assert.equal(json('data/audio/opening.json').seconds,screen.seconds)
})

// CPU CI reads LFS pointers. Packaging also verifies the downloaded bytes.
function assetDigest(filename) {
  const payload=readFileSync(filename)
  const pointer=/^version https:\/\/git-lfs\.github\.com\/spec\/v1\r?\noid sha256:([a-f0-9]{64})\r?\nsize \d+\s*$/.exec(payload.subarray(0,256).toString())
  if(pointer)return pointer[1]
  if(filename.endsWith('.mp4'))assert.equal(payload.toString('ascii',4,8),'ftyp')
  return createHash('sha256').update(payload).digest('hex')
}

test('The second feature requires its own complete camera ledger, caption track and stream index',()=>{
  const receipt=json('data/film-release.json').keys
  if(!receipt)return // This approval is independent of opening_film.
  const plan=json('data/art/keys.json')
  const sound=json('data/audio/keys.json')
  const master=json('film/keys-manifest.json')
  const stem='film/out/meanwhile-in-the-keys'
  assert.equal(receipt.manifest_sha256,assetDigest('film/keys-manifest.json'))
  assert.equal(receipt.reviewed_frames,plan.end)
  assert.equal(plan.fps*sound.seconds,plan.end)
  assert.equal(master.end,plan.end)
  for(const field of ['master','delivery','black','fps'])assert.deepEqual(master[field],plan[field])
  assert.deepEqual(master.camera,plan.markers)
  assert.equal(master.samples,json('data/art/keys-print.json').production.samples)
  assert.deepEqual(master.columns,['frame','negative','grade','master','delivery'])
  assert.equal(master.frames.length,plan.end)
  master.frames.forEach(([frame,...digests],index)=>{
    assert.equal(frame,index+1)
    assert.equal(digests.length,4)
    for(const hash of digests)assert.match(hash,/^[a-f0-9]{64}$/)
  })
  assert.equal(receipt.sha256,assetDigest(stem+'.mp4'))
  assert.equal(receipt.captions_sha256,assetDigest(stem+'.en.vtt'))
  assert.equal(receipt.index_sha256,assetDigest(stem+'.mse.json'))
  const index=json(stem+'.mse.json')
  assert.equal(index.sha256,receipt.sha256)
  assert.equal(index.duration,sound.seconds)
  assert.ok(index.size<json('data/delivery.json').maximum_bytes)
  assert.ok(receipt.peak_cycles<=3 && receipt.red_cycles<=3)
  assert.match(receipt.mix_sha256,/^[a-f0-9]{64}$/)
})

test('Only the reviewed cut can ship in a production build',()=>{
  const release=json('data/film-release.json')
  if(!json('data/flags.json').defaults.opening_film) {
    assert.equal(release.reviewed_frames,0)
    assert.equal(release.sha256,'')
    return
  }
  const master=json('film/manifest.json')
  const plan=json('data/art/opening.json')
  assert.equal(release.reviewed_frames,plan.end)
  assert.equal(master.frameCount,plan.end)
  assert.equal(master.frames.length,plan.end)
  assert.equal(master.fps,plan.fps)
  assert.deepEqual(master.shots,plan.markers)
  assert.equal(master.render.engine,'CYCLES')
  assert.equal(master.render.denoise,true)
  assert.ok(master.render.samples>=plan.render.samples)
  assert.deepEqual(master.master.target,plan.master)
  assert.equal(master.sceneSha256,assetDigest('film/bath-times-over.blend'))
  assert.deepEqual(master.lenses,json('data/art/lenses.json').cuts)
  let next=1
  for(const unit of master.renderUnits){
    const name=Object.keys(timeline.sets).find(key=>unit.scene==='opening-'+key+'.blend')
    assert.ok(name,unit.scene)
    assert.equal(unit.first,next)
    assert.ok(Number.isInteger(unit.last)&&unit.last>=unit.first)
    const {first,last}=timeline.sets[name]
    assert.ok(first<=unit.first&&unit.last<=last)
    assert.match(unit.sha256,/^[a-f0-9]{64}$/)
    next=unit.last+1
  }
  assert.equal(next,plan.end+1)
  assert.equal(master.frameCount,screen.seconds*master.fps)
  assert.deepEqual(master.delivery.size,[screen.width,screen.height])
  for(const [i,[frame,linear,graded]] of master.frames.entries()) {
    assert.equal(frame,i+1)
    assert.match(linear,/^[a-f0-9]{64}$/)
    assert.match(graded,/^[a-f0-9]{64}$/)
  }
  const stills=json('data/art/screening.json').stills
  assert.deepEqual(Object.keys(stills),Object.keys(plan.markers))
  for(const [name,f] of Object.entries(stills)){
    const [start,end]=plan.markers[name]
    assert.ok(f>=start&&f<=end,name)
    assert.equal(assetDigest('film/storyboard/'+name+'.png'),master.frames[f-1][2],name)
  }
  assert.equal(release.sha256,assetDigest('film/out/bath-times-over.mp4'))
})

test('Ten camera moves and all visible sets occupy one 24 fps cut',()=>{
  assert.equal(timeline.fps,24)
  assert.equal(timeline.shots.length,10)
  assert.equal(timeline.end,screen.seconds*timeline.fps)
  assert.equal(json('film/record.json').steps.find(step=>step.record).steps.at(-1).frames+1,timeline.end)
  assert.ok(tracks('opening',timeline))
  const cut=edit(stage,timeline)
  assert.equal(cut.timeline.shots.length,12)
  assert.ok(tracks('opening',cut.timeline))
  assert.ok(sets(cut.previs,cut.timeline))
  assert.throws(()=>edit(stage,timeline,{F04_Two:[941]}))
  assert.ok(sets(stage,timeline))
  for (const model of new Set([...stage.cameras,...stage.movers].map(row=>row.model))) {
    // On CPU CI only the LFS pointer is present.
    assert.match(read('models/'+model+'.prov.yaml'),/\blicense:\s*['"]?original/)
  }
  const bad=structuredClone(stage)
  bad.movers[0].keys[0][0]++
  assert.throws(()=>sets(bad,timeline))
})

test('The briefing tape stays blank through the reply, then the salute plays',()=>{
  assert.equal(stage.briefing.shots.length,3)
  assert.ok(tracks('briefing',stage.briefing))
  const cues=json('data/cinema.json').briefing
  const voices=json('data/audio/briefing.json')
  const first=stage.briefing.shots[2].first/stage.briefing.fps
  const lines=json('data/strings.json')
  const g=json('data/art/gesture.json')
  const gag=json('data/gags.json').vitamin_c
  assert.equal(lines['m01.brief.03'].speaker,'Yuzu')
  assert.equal(cues.bottle_s-cues.rattle_s,gag.rattle.lead_before_picture_s)
  assert.ok(cues.call_sign_s>=cues.bottle_s+gag.beats.preflight.seconds*g.lower)
  assert.ok(cues.reply_s<cues.gulp_s&&cues.gulp_s<cues.pencil_s)
  const mix=json('data/mix.json').flight
  assert.ok(cues.pencil_s+mix.attack_s<cues.name_s,'The gulp tail covers the final order')
  assert.ok(cues.name_s>=first)
  assert.ok(cues.salute_s>=cues.name_s)
  const act=json('data/audio/act.json')
  const ids=Object.keys(voices.lines).sort()
  assert.equal(ids.length,4*(act.missions.length+1))
  assert.equal(voices.fps,stage.briefing.fps)
  const tape=speech(voices)
  const reordered={...voices,lines:Object.fromEntries(Object.entries(voices.lines).reverse())}
  assert.equal(speech(reordered),tape)
  const missing=structuredClone(voices)
  delete missing.lines['m02.brief.02']
  assert.throws(()=>speech(missing))
  for(const key of ids) {
    const entry=lines[key]
    assert.ok(tape.includes(JSON.stringify(key)))
    assert.ok(Math.abs(voices.lines[key].length-voices.fps*entry.duration_s)<1.05,key)
    assert.ok(voices.lines[key].some(n=>n>0.7),key)
    assert.ok(voices.lines[key].every(n=>n>=0&&n<=1),key)
    const slot=Number(key.slice(-1))
    // The flight tape has silent tails. Only breath or silence may run into
    // the next performance or the pilot's gulp.
    if(slot===2||slot===3) {
      const time=slot===2?cues.reply_s-cues.call_sign_s:cues.gulp_s-cues.reply_s
      const tail=voices.lines[key].slice(Math.round(time*voices.fps))
      assert.ok(tail.every(amplitude=>amplitude<cues.mouth_min),key)
    }
  }
})

test('Act 1 pairs every authored line with the right actor, subtitle and take',()=>{
  const act=json('data/audio/act.json')
  const lines=json('data/strings.json')
  for(const name of act.missions) {
    const mission=json('data/missions/'+name+'.json')
    for(const row of [...mission.briefing,...mission.beats,mission.finish]) {
      const parts=row.id==='m04.bridge.01'?[row.id,'m04.bridge.02']:[row.id]
      assert.equal(parts.map(key=>lines[key].caption).join(' '),row.caption)
      for(const id of parts) {
        assert.equal(lines[id].speaker,row.speaker)
        assert.ok(act.voice[id])
        if(!id.includes('.brief.')&&id!=='m05.peel.01')assert.ok(lines[id].duration_s<3,id)
      }
    }
  }
  const mix=json('data/mix.json').flight
  for(const [cue,score] of Object.entries(act.score))assert.equal(mix[cue+'_bpm'],score.tempo_bpm)
  const review=json('data/measurement.json').radio
  for(const cue of review.lines)assert.ok(lines[cue]?.file?.startsWith('vo/'),cue)
  assert.ok(mix.burner_ignition>0&&mix.burner_ignition<mix.burner)
  assert.ok(mix.radio_ambience>0&&mix.radio_ambience<1)
})

test('The Keys news bulletin, foley and fan tail have the approved words and timing',()=>{
  const plan=json('data/art/keys.json')
  const audio=json('data/audio/keys.json')
  const words=json('data/strings.json')
  const source=read('film/out/meanwhile-in-the-keys.en.vtt').replaceAll('\r','')
  assert.match(captions(source,true),/namespace film::keysMovie/)
  assert.throws(()=>captions(source.replace('00:00:43.950','00:00:44.100'),true))
  const [header,...blocks]=source.trim().split(/\n\n+/)
  assert.equal(header,'WEBVTT')
  assert.equal(audio.fps,plan.fps)
  assert.equal(audio.seconds*plan.fps,plan.end)
  assert.equal(audio.black_at*plan.fps+1,plan.black)
  assert.equal(blocks.length,audio.captions.length)
  const spoken=new Map()
  const time=stamp=>stamp.split(':').reduce((n,t)=>n*60+Number(t),0)
  let end=0
  audio.captions.forEach(([a,b,id,start,stop],i)=>{
    const [timing,...text]=blocks[i].split('\n')
    const [from,to]=timing.split(' --> ').map(time)
    assert.ok(end<=a&&a<b&&b<=audio.seconds)
    assert.ok(Math.abs(from-a)<.001&&Math.abs(to-b)<.001)
    end=b
    const entry=words[id]
    const line=text.join(' ')
    if(!entry)return assert.equal(line,id)
    const excerpt=entry.caption.split(/\s+/).slice(start,stop)
    assert.equal(line,entry.speaker+': '+excerpt.join(' '))
    spoken.set(id,[...(spoken.get(id)??[]),...excerpt])
  })
  for(const [,id] of audio.voices)assert.equal(spoken.get(id)?.join(' '),words[id].caption)
  assert.match(spoken.get('film.keys.anchor').join(' '),/\bCitrus Command\b/)
  assert.ok(end>audio.black_at)
})

test('Every timed line and effect in the mix has a matching WebVTT cue',()=>{
  const source=read('film/out/bath-times-over.en.vtt').replaceAll('\r','')
  assert.ok(captions(source))
  const lines=json('data/strings.json')
  const sheet=json('data/audio/opening.json')
  const timed=source.trim().split(/\n\n+/).slice(1)
  assert.equal(timed.length,sheet.captions.length)
  const ms=value=>value.split(':').reduce((n,t)=>n*60+Number(t),0)
  sheet.captions.forEach(([a,b,id],i)=>{
    const words=lines[id]
    const [stamp,line]=timed[i].split('\n')
    const [from,to]=stamp.split(' --> ').map(ms)
    assert.ok(Math.abs(a-from)<.001&&Math.abs(b-to)<.001)
    assert.equal(line,words?words.speaker+': '+words.caption:id)
  })
  assert.throws(()=>captions(source.replace('00:00:03.300','00:00:09.000')))
})

class Element extends EventTarget {
  children=[]
  track={}
  currentTime=0
  setAttribute(name,value){this[name]=value}
  appendChild(child){this.children.push(child)}
  remove(){this.removed=true}
  removeAttribute(name){delete this[name]}
  play(){return Promise.resolve()}
  focus(){this.focused=true}
  pause(){this.paused=true}
  load(){this.reset=true}
  emit(type){this.dispatchEvent(new Event(type))}
}

const labels=json('data/strings.json')
class Document extends EventTarget {
  body=new Element()
  createElement(kind) {
    const element=new Element()
    if(kind==='video'&&this.play)element.play=this.play
    return element
  }
  get leader(){return this.body.children.find(row=>row.id==='film-leader'&&!row.removed)}
  press(key,repeat=false) {
    return this.dispatchEvent(Object.assign(new Event('keydown',{cancelable:true}),{key,repeat}))
  }
}

test('Only a staged second feature can select its own title, soundtrack and captions',()=>{
  const dom=new Document()
  const opening=new FilmScreen(dom,labels,{sha256:'opener'})
  assert.throws(()=>opening.play(.5,true,true),/not staged/)
  assert.equal(dom.body.children.length,0)
  const player=new FilmScreen(dom,labels,{sha256:'opener'},{sha256:'second'})
  assert.equal(dom.body.children.length,0)
  player.play(.5,true,true)
  const second=player.movie
  assert.equal(second.src,'./meanwhile-in-the-keys.mp4')
  assert.equal(second.volume,.5)
  assert.equal(second['aria-label'],labels['keys.title'])
  assert.equal(second.children[0].src,'./meanwhile-in-the-keys.en.vtt')
  assert.equal(second.children[0].track.mode,'showing')
  player.play(.8,false)
  assert.ok(second.removed)
  assert.equal(player.movie.src,'./bath-times-over.mp4')
  assert.equal(player.movie.children[0].track.mode,'disabled')
  player.stop()
})

test('A missing Keys range index keeps the same title and track for direct playback',async t=>{
  const dom=new Document()
  let source
  dom.defaultView={
    location:{protocol:'https:'},ManagedMediaSource:class {},
    MediaSource:class extends EventTarget{constructor(){super();source=this}},
    URL:{createObjectURL:()=>'blob:local',revokeObjectURL:()=>{}}
  }
  const got=[]
  t.mock.method(globalThis,'fetch',async url=>{got.push(url);return new Response(null,{status:404})})
  t.mock.method(console,'warn',()=>{})
  const player=new FilmScreen(dom,labels,{sha256:'first'},{sha256:'second'})
  player.play(.65,true,true)
  source.dispatchEvent(new Event('sourceopen'))
  await new Promise(done=>setImmediate(done))
  assert.deepEqual(got,['./meanwhile-in-the-keys.mse.json'])
  assert.equal(player.movie.src,'./meanwhile-in-the-keys.mp4')
  assert.equal(player.movie.children[0].src,'./meanwhile-in-the-keys.en.vtt')
  assert.equal(player.movie['aria-label'],labels['keys.title'])
  assert.equal(player.movie.volume,.65)
  player.stop()
})

test('Unsupported streaming falls back before playback and never replays a line on a late error',async t=>{
  const dom=new Document()
  let source
  const revoked=[]
  dom.defaultView={
    location:{protocol:'https:'},ManagedMediaSource:class {},
    MediaSource:class extends EventTarget{constructor(){super();source=this}},
    URL:{createObjectURL:()=> 'blob:local',revokeObjectURL:s=>revoked.push(s)}
  }
  t.mock.method(globalThis,'fetch',async()=>new Response(null,{status:404}))
  t.mock.method(console,'warn',()=>{})
  const film=new FilmScreen(dom,labels,{sha256:'reviewed'})
  film.play(.6,true)
  assert.equal(film.movie.src,'blob:local')
  source.dispatchEvent(new Event('sourceopen'))
  await new Promise(done=>setImmediate(done))
  assert.equal(film.movie.src,'./bath-times-over.mp4')
  assert.equal(film.movie.volume,.6)
  assert.equal(film.movie.children[0].track.mode,'showing')
  assert.deepEqual(revoked,['blob:local'])
  dom.play=async()=>{throw new DOMException('Click to play','NotAllowedError')}
  film.play(.6,true)
  await new Promise(done=>setImmediate(done))
  assert.equal(film.state,'blocked')
  const prompt=dom.leader
  source.dispatchEvent(new Event('sourceopen'))
  await new Promise(done=>setImmediate(done))
  assert.ok(prompt.removed)
  assert.equal(film.movie.src,'./bath-times-over.mp4')
  assert.equal(film.state,'blocked')
  assert.ok(dom.leader)
  delete dom.play
  film.play(.6,true)
  const shown=film.movie
  shown.emit('playing')
  shown.currentTime=1
  source.dispatchEvent(new Event('sourceopen'))
  await new Promise(done=>setImmediate(done))
  assert.equal(film.state,'error')
  assert.equal(film.movie,shown)
  film.stop()
  assert.deepEqual(revoked,['blob:local','blob:local','blob:local'])
})

test('A failed decoder releases the screen and cannot stop a fresh showing',async()=>{
  const dom=new Document(),body=dom.body
  const film=new FilmScreen(dom,labels)
  assert.equal(body.children.length,0)
  film.play(.8,true)
  const first=film.movie
  assert.equal(first.volume,.8)
  assert.equal(first.children[0].track.mode,'showing')
  first.currentTime=38
  first.emit('playing')
  assert.equal(dom.leader,undefined)
  assert.ok(dom.press('Enter'))
  assert.equal(film.time(),38)
  film.skip(.6)
  assert.match(film.notch.textContent,/60%/)
  film.skip(0)
  assert.equal(film.notch.textContent,"Hold a key to skip")
  first.children[0].emit('error')
  assert.equal(film.time(),-1)
  assert.equal(film.position,38)
  film.play(0,false)
  assert.ok(first.removed&&first.paused&&first.reset)
  assert.ok(film.movie.muted)
  assert.equal(film.movie.children[0].track.mode,'disabled')
  first.emit('error')
  assert.equal(film.time(),0)
  film.movie.emit('ended')
  assert.equal(film.time(),-2)
  film.stop()
  assert.equal(film.movie,null)
  assert.equal(film.notch,null)
  assert.equal(film.state,'idle')
})

test('A failed packaged decoder gets one fresh read on selection, with no automatic download',()=>{
  for(const protocol of ['capy:','https:','http:']){
    const dom=new Document()
    dom.location={protocol}
    const screen=new FilmScreen(dom,labels)
    const src='./bath-times-over.mp4'
    screen.play(.6,true)
    const first=screen.movie
    assert.equal(first.src,src)
    first.emit('error')
    assert.equal(screen.movie,first)
    for(const n of [1,2]){
      screen.stop()
      assert.equal(screen.movie,null)
      screen.play(.6,true)
      assert.equal(screen.movie.src,protocol==='capy:'?src+'?retry='+n:src)
      assert.equal(screen.movie.children[0].src,'./bath-times-over.en.vtt')
      if(n===1)screen.movie.emit('error')
    }
    first.emit('error') // Late signal from the old decoder.
    screen.movie.emit('ended')
    screen.play(.6,true)
    assert.equal(screen.movie.src,src)
    screen.stop() // Ordinary skip.
    screen.play(.6,true)
    assert.equal(screen.movie.src,src)
    screen.movie.children[0].emit('error')
    screen.play(.6,true)
    assert.equal(screen.movie.src,src)
    screen.stop()
  }
})

test('Autoplay retries in a gesture, keeps captions and leaves other keys for skip',async()=>{
  const dom=new Document()
  const denied=new DOMException('Needs a gesture','NotAllowedError')
  let attempts=0
  dom.play=()=>++attempts<3?Promise.reject(denied):Promise.resolve()
  const film=new FilmScreen(dom,labels)
  film.play(.6,true)
  const movie=film.movie
  const [,status,button]=dom.leader.children
  assert.equal(status.textContent,labels['opening.loading'])
  assert.ok(button.hidden&&dom.press('Enter'))
  await Promise.resolve()
  assert.equal(film.time(),-3)
  assert.equal(status.textContent,labels['opening.retry'])
  assert.equal(button['aria-describedby'],status.id)
  assert.ok(button.focused&&!button.hidden)
  assert.ok(dom.press('q'))
  film.skip(.35)
  assert.match(film.notch.textContent,/35%/)
  dom.press('Enter',true)
  assert.equal(attempts,1)
  assert.equal(dom.press('Enter'),false)
  assert.equal(attempts,2)
  await Promise.resolve()
  assert.equal(film.time(),-3)
  button.emit('click')
  assert.equal(attempts,3)
  assert.equal(film.movie,movie)
  assert.equal(movie.volume,.6)
  assert.equal(movie.children[0].track.mode,'showing')
  assert.ok(button.hidden&&dom.press('Enter'))
  movie.emit('playing')
  assert.equal(dom.leader,undefined)
  assert.equal(film.time(),0)
  assert.ok(dom.press('Enter'))
  film.stop()
})

test('Skip during the permission prompt cleans up and real decoder errors still exit',async()=>{
  const dom=new Document(),film=new FilmScreen(dom,labels)
  dom.play=()=>{throw new DOMException('Needs a gesture','NotAllowedError')}
  film.play(0,false)
  assert.ok(film.movie.muted)
  assert.equal(dom.leader.children[1].textContent,labels['opening.muted'])
  assert.equal(film.time(),-3)
  film.stop()
  assert.equal(dom.leader,undefined)
  assert.ok(dom.press('Enter'))
  dom.play=()=>Promise.reject(new DOMException('No decoder','NotSupportedError'))
  film.play(.5,true)
  await Promise.resolve()
  assert.equal(film.time(),-1)
  assert.equal(dom.leader,undefined)
  assert.ok(dom.press('Enter'))
  film.stop()
})


test('Screening clocks include startup, repeated waits and the actual end before motion',()=>{
  const media=[
    {kind:'attached',at:10,codec:'probably'},
    {kind:'waiting',at:15,seconds:0},{kind:'playing',at:155},
    {kind:'waiting',at:2000,seconds:1.8},{kind:'waiting',at:2110,seconds:1.8},
    {kind:'playing',at:4800},{kind:'ended',at:93000},{kind:'removed',at:93030,progress:0}
  ]
  const states=[{label:'preflight',seconds:0,at:93040},{label:'B01_Step',seconds:0,at:93110},
    {label:'B01_Step',seconds:.01,at:93420}]
  const {film}=report({rows:[],states,media})
  checkFilm(film,'ended')
  assert.throws(()=>checkFilm(film,'skipped'))
  assert.equal(film.firstB01Ms,93420)
  assert.equal(film.handoffMs,420)
  assert.equal(film.playingMs,155)
  assert.equal(film.endedMs,93000)
  assert.equal(film.skippedMs,null)
  assert.equal(film.waitingMs,2940)
  assert.deepEqual(film.waits.map(w=>w.durationMs),[140,2800])
})

test('The skip probe only accepts explicit lack of codec support or a completed hold',()=>{
  const states=[{label:'B01_Step',at:1500,seconds:.01}]
  const result=(...media)=>report({rows:[],states,media}).film
  const attach={kind:'attached',at:0,codec:''},failed={kind:'error',at:2,code:4}
  const removed={kind:'removed',at:1000,progress:96},hold={kind:'holding',at:15}
  const unsupported=result(attach,failed,removed)
  assert.equal(unsupported.outcome,'no-codec')
  checkFilm(unsupported,'skipped')
  assert.throws(()=>checkFilm(unsupported,'ended'))
  checkFilm(result(),'absent')
  for(const bad of [result(),result(attach,removed),result(attach,hold,{...removed,progress:4}),
    result(attach,{kind:'playing',at:1},failed,removed),result({...attach,codec:'probably'},failed,removed),
    result(attach,hold,{...failed,code:3},removed),result(attach,{...failed,code:2},removed),
    result(attach,{kind:'caption-error',at:2},removed)]){
    assert.throws(()=>checkFilm(bad,'skipped'))
    assert.throws(()=>checkFilm(bad,'ended'))
  }
})

test('The standalone browser probe sees the skip even when the movie leaves between snapshots',async()=>{
  let clock=0,changes,done=false
  const subscriptions=new Map(),body={}
  const document={body,addEventListener:(kind,f)=>subscriptions.set(kind,f),
    removeEventListener:(kind,f)=>{if(subscriptions.get(kind)===f)subscriptions.delete(kind)}}
  class Observer {
    constructor(f){changes=f}
    observe(){}
    disconnect(){done=true}
  }
  const movie={id:'opening-film',currentTime:0,canPlayType:()=>'probably'}
  const badge={id:'film-skip',textContent:'Hold a key to skip'}
  const game={frames:0,state:'playing',resolution:{},async snapshot(){
    return {game:clock<1100?{mode:'opening'}:clock===1100?
      {mode:'briefing',scene:'B01_Step',sceneSeconds:.02}:{mode:'easy',viewReady:true}}
  }}
  const ticks=[0,10,20,1000,1020,1100,2200,2210]
  const requestAnimationFrame=callback=>queueMicrotask(()=>{
    clock=ticks.shift()
    assert.notEqual(clock,undefined)
    game.frames++
    if(clock===10){
      changes([{target:body,addedNodes:[movie,badge],removedNodes:[]}])
      subscriptions.get('waiting')({type:'waiting',target:movie})
    }
    if(clock===20||clock===1000){
      badge.textContent=clock===20?'Skip   2%':'Skip   98%'
      changes([{target:badge}])
    }
    if(clock===1020)changes([{target:body,addedNodes:[],removedNodes:[badge,movie]}])
    callback(clock)
  })
  // Safari receives just the source of each function, without module imports.
  const probe=runInNewContext('('+record.toString()+')',{document,MutationObserver:Observer,
    game,requestAnimationFrame,performance:{now:()=>clock},navigator:{},innerWidth:1440,innerHeight:900,devicePixelRatio:2})
  const samples=await probe({probeMs:1100,flightMs:10})
  const {film}=runInNewContext('('+report.toString()+')')(samples)
  checkFilm(film,'skipped')
  assert.equal(film.holdingMs,20)
  assert.equal(film.skippedMs,1020)
  assert.equal(film.waitingMs,1010)
  assert.equal(film.handoffMs,80)
  assert.equal(subscriptions.size,0)
  assert.ok(done)
})
