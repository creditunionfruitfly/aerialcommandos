import {test} from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {createHash} from 'node:crypto'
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
  assert.ok(cues.pencil_s<cues.name_s&&cues.name_s>=first)
  assert.ok(cues.salute_s>=cues.name_s)
  assert.equal(Object.keys(voices.lines).length,4)
  assert.ok(speech(voices))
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
