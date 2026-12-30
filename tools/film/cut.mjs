// Bake the authored camera samples, cuts and captions for the two players.
// Keep Blender's horizontal sensor fit over the engine's 24 mm vertical gate.
import { readFileSync,writeFileSync,existsSync } from 'node:fs'
import { strict as assert } from 'node:assert'
import { fileURLToPath } from 'node:url'
import { resolve } from 'node:path'

const root=fileURLToPath(new URL('../../',import.meta.url))
const read=path=>readFileSync(resolve(root,path),'utf8')
const json=path=>JSON.parse(read(path))
const real=n=>{assert.ok(Number.isFinite(n));return 'float('+Number(n.toFixed(8))+')'}
const vector=v=>'glm::vec3{'+v.map(real).join(',')+'}'
const vec=(a,b,scale=1)=>a.map((x,i)=>x+scale*b[i])
const cross=([i,j,k],[x,y,z])=>[j*z-k*y,k*x-i*z,i*y-j*x]
const dot=(u,v)=>u.reduce((s,x,i)=>s+x*v[i],0)
const unit=v=>v.map(x=>x/Math.hypot(...v))
const screen=json('data/cinema.json').screen

// Hard insert cuts share a camera object in Blender. Keep the interval
// boundaries separate so the spline never travels through the set between them.
export function edit(previs,timeline,inserts=json('data/cinema.json').inserts) {
  const shots=[],cameras=[]
  for(const [i,shot] of timeline.shots.entries()) {
    const camera=previs.cameras[i]
    assert.equal(camera.name,shot.name)
    assert.equal(camera.first,shot.first)
    assert.equal(camera.last,shot.last)
    const frames=[shot.first,...(inserts[shot.name]??[]),shot.last+1]
    for(let j=1;j<frames.length;j++) {
      const first=frames[j-1],last=frames[j]-1
      const keys=shot.keys.filter(k=>k[0]>=first&&k[0]<=last)
      assert.ok(keys.length>=2&&keys[0][0]===first&&keys.at(-1)[0]===last,shot.name+' insert at frame '+first)
      shots.push({...shot,first,last,keys})
      cameras.push({...camera,first,last})
    }
  }
  return {previs:{...previs,cameras},timeline:{...timeline,shots}}
}

export function tracks(name,source) {
  const {shots,fps,end,sensorMm=36}=source
  const groups=[]
  const cuts=[]
  let next=1
  for(const [index,shot] of shots.entries()){
    const {first,last,keys,fovYDeg,lensMm,fStop=0}=shot
    assert.equal(first,next,shot.name)
    assert.equal(keys[0][0],first)
    assert.equal(keys.at(-1)[0],last)
    assert.ok(/^[a-zA-Z][a-zA-Z_0-9]+$/.test(shot.name))
    next=last+1
    const focal=fovYDeg?12/Math.tan(fovYDeg*Math.PI/360):lensMm*24*screen.width/(sensorMm*screen.height)
    const rows=keys.map((k,i)=>{
      assert.equal(k.length,11)
      assert.ok(!i||k[0]>keys[i-1][0])
      const eye=k.slice(1,4),target=k.slice(4,7),up=k.slice(7,10)
      const line=unit(vec(target,eye,-1))
      const side=unit(cross(line,[0,1,0]))
      const roll=Math.atan2(dot(up,side),dot(up,cross(side,line)))
      const focus=vec(eye,line,k[10])
      return '{.at='+real((k[0]-first)/fps)+',.eye='+vector(eye)+',.target='+vector(target)+',.roll='+real(roll)+
        ',.focal='+real(focal)+',.stop='+real(fStop)+',.focus='+vector(focus)+'}'
    })
    groups.push('inline const engine::camera::Key track'+index+'[]{\n'+rows.join(',\n')+'\n};')
    cuts.push('{.keys=track'+index+',.seconds='+real((last-first+1)/fps)+'}')
  }
  assert.equal(next-1,end)
  return ['namespace '+name+' {', ...groups,
    'inline const engine::camera::Shot shots[]{'+cuts.join(',')+'};',
    'inline constexpr const char* names[]{'+shots.map(s=>JSON.stringify(s.name)).join(',')+'};',
    'inline constexpr float fps='+real(fps)+', seconds='+real(end/fps)+';','}'].join('\n')
}

// The same model may appear in more than one set. Load its pack once.
export function sets({cameras,movers},{shots,end}) {
  const assets=[...new Set([...cameras,...movers].map(row=>row.model))]
  for(const file of assets)assert.match(file,/^film-[a-z-]+\.glb$/)
  assert.equal(cameras.length,shots.length)
  const follow=json('data/cinema.json').follow
  const backgrounds=cameras.map(({name,first,last,model,background},i)=>{
    assert.equal(name,shots[i].name)
    assert.equal(first,shots[i].first)
    assert.equal(last,shots[i].last)
    assert.equal(background.length,3)
    const subject=movers.findIndex(m=>m.name===follow[name])
    if(follow[name])assert.ok(subject>=0 && movers[subject].first<=first && movers[subject].last>=last)
    return '{'+assets.indexOf(model)+','+vector(background)+','+subject+'}'
  })
  const samples=[]
  const routes=movers.map(({first,last,model,keys},i)=>{
    assert.ok(first>=1&&last<=end&&first<last)
    assert.equal(first,keys[0][0])
    assert.equal(last,keys.at(-1)[0])
    const rows=keys.map(([at,x,y,z,yaw],j)=>{
      assert.ok(j===0||at>keys[j-1][0])
      return '{'+real(at)+','+vector([x,y,z])+','+real(yaw*Math.PI/180)+'}'
    })
    samples.push('inline constexpr Key mover'+i+'[]{'+rows.join(',\n')+'};')
    return '{'+assets.indexOf(model)+',mover'+i+'}'
  })
  return ['namespace opening {',
    'struct Set { unsigned model; glm::vec3 background; int subject; };',
    'struct Key { float frame; glm::vec3 at; float yaw; };',
    'struct Mover { unsigned model; std::span<const Key> keys; };',
    'inline constexpr const char* models[]{'+assets.map(name=>JSON.stringify(name.replace('.glb','.pack'))).join(',')+'};',
    'inline constexpr Set sets[]{'+backgrounds.join(',')+'};',...samples,
    'inline constexpr Mover movers[]{'+routes.join(',')+'};','}'].join('\n')
}

export function captions(source,keys=false) {
  const duration=keys?json('data/audio/keys.json').seconds:screen.seconds
  const [header,...cues]=source.trim().replaceAll('\r','').split(/\n\n+/)
  assert.equal(header,'WEBVTT')
  const seconds=str=>str.split(':').reduce((total,n)=>total*60+Number(n),0)
  let last=0
  const rows=cues.map(cue=>{
    const [times,...lines]=cue.split('\n')
    const [from,to]=times.split(' --> ').map(seconds)
    assert.ok(from>=last&&to>from&&to<=duration)
    last=to
    return '{'+real(from)+','+real(to)+','+JSON.stringify(lines.join(' '))+'}'
  })
  return [keys?'namespace film::keysMovie {':'namespace film {','struct Caption { float from,to; std::string_view text; };',
    'inline constexpr Caption captions[]{'+rows.join(',\n')+'};',
    'inline std::string_view subtitle(double time) {for(const auto& line:captions)if(time>=line.from&&time<line.to)return line.text;return {};}','}'].join('\n')
}

export function speech(data) {
  const ids=Object.keys(data.lines).sort()
  const rows=ids.map((id,i)=>{
    const number=String(1+Math.floor(i/4)).padStart(2,'0')
    assert.equal(id,'m'+number+'.brief.0'+(i%4+1))
    return data.lines[id]
  })
  assert.equal(rows.length%4,0)
  const width=Math.max(...rows.map(v=>v.length))+1
  return ['namespace speech {','inline constexpr float fps='+real(data.fps)+';',
    'inline constexpr std::string_view ids[]{'+ids.map(id=>JSON.stringify(id)).join(',')+'};',
    'inline constexpr float opening[]['+width+']{'+rows.map(r=>'{'+r.map(real).join(',')+'}').join(',\n')+'};','}'].join('\n')
}

if(process.argv[1]&&resolve(process.argv[1])===fileURLToPath(import.meta.url)){
  const output=process.argv[2]
  const {previs,timeline}=edit(json('data/art/previs.json'),json('data/art/opening-tracks.json'))
  const brief=previs.briefing
  const preparing=json('data/strings.json')['briefing.preparing']
  assert.ok(typeof preparing==='string'&&preparing.length)
  const text=['#pragma once','#include <engine/render/camera-shots.hpp>','#include <string_view>','#include <span>',
    'namespace briefing { inline constexpr std::string_view preparing='+JSON.stringify(preparing)+'; }',
    tracks('briefing',brief),tracks('opening',timeline),sets(previs,timeline),
    speech(json('data/audio/briefing.json')),captions(read('film/out/bath-times-over.en.vtt')),
    captions(read('film/out/meanwhile-in-the-keys.en.vtt'),true),''].join('\n')
  if(!existsSync(output)||readFileSync(output,'utf8')!==text)writeFileSync(output,text)
}
