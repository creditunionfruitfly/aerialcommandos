import { checkBroadcast } from './broadcast.mjs'
import { readFileSync, readdirSync, existsSync, mkdirSync, writeFileSync } from 'node:fs'
import { resolve } from 'node:path'
import { pathToFileURL } from 'node:url'
import { createHash } from 'node:crypto'
import { strict as assert } from 'node:assert'
import { parse } from 'yaml'
import { OggVorbisDecoder } from '@wasm-audio-decoders/ogg-vorbis'
import { checkRecord } from '../provenance/assets.mjs'

const strings = JSON.parse(readFileSync('data/strings.json'))
const pattern = JSON.parse(readFileSync('data/gags.json')).vitamin_c.rattle.pattern_s
const read = file => readFileSync(file, 'utf8')
const boarding = JSON.parse(read('data/cinema.json')).briefing
const mix = JSON.parse(read('data/mix.json')).flight
const credits = read('CREDITS.md')
const hash = bytes => createHash('sha256').update(bytes).digest('hex')
const rows = []
const decoder = new OggVorbisDecoder()
await decoder.ready

function wave(bytes) {
  assert.equal(bytes.toString('ascii',0,4),'RIFF')
  assert.equal(bytes.toString('ascii',8,12),'WAVE')
  assert.equal(bytes.readUInt32LE(4)+8,bytes.length)
  let hz, channelData
  for (let i=12; i+8<=bytes.length;) {
    const name = bytes.toString('ascii',i,i+4), length=bytes.readUInt32LE(i+4)
    i += 8
    assert.ok(i+length<=bytes.length)
    if(name==='fmt ') {
      assert.equal(bytes.readUInt16LE(i),1,'expected PCM')
      assert.equal(bytes.readUInt16LE(i+2),1,'expected mono')
      assert.equal(bytes.readUInt16LE(i+14),16,'expected signed 16 bit')
      hz=bytes.readUInt32LE(i+4)
    }
    if(name==='data') {
      const pcm=new Float32Array(length/2)
      for(let n=0;n<pcm.length;n++) pcm[n]=bytes.readInt16LE(i+n*2)/32768
      channelData=[pcm]
    }
    i+=length+(length%2)
  }
  return {sampleRate:hz,channelData}
}

const soundDirs=['sounds',...readdirSync('theaters').map(t=>'theaters/'+t+'/sounds').filter(path=>existsSync(path))]
const files = soundDirs.flatMap(dir=>readdirSync(dir,{recursive:true}).map(file=> dir+'/'+file.replaceAll('\\','/')))
  .filter(file=>/\.(ogg|wav|mp3)$/i.test(file)).sort()
const voices = new Set()
const cues = new Map()
for (const file of files) {
  try {
    const bytes=readFileSync(file)
    const record=parse(read(file+'.prov.yaml'))
    checkRecord(record,credits)
    if(record.sha256) assert.equal(hash(bytes),record.sha256,'content differs from sidecar')
    assert.match(file,/^(?:theaters\/[a-z0-9-]+\/)?sounds\/(?:title\.ogg|film\/bath_times_over\.ogg|(?:fx\/fx_[a-z0-9_]+_\d\d\.wav|loops\/loop_[a-z0-9_]+\.ogg|vo\/vo_[a-z0-9_]+\.ogg|music\/mus_[a-z0-9_]+\.ogg))$/)
    const {sampleRate,channelData,errors}=file.endsWith('.wav')?wave(bytes):await decoder.decodeFile(bytes)
    assert.equal(sampleRate,48000)
    assert.equal(errors?.length??0,0,'Vorbis errors')
    const music=file==='sounds/title.ogg'||file.includes('/music/')
    const film=file.includes('/film/')
    assert.equal(channelData.length,music||film?2:1)
    const n=channelData[0].length
    const duration=n/sampleRate
    assert.ok(duration>.04)
    if(film) {
      const sheet=JSON.parse(read('data/audio/opening.json'))
      assert.equal(n,sheet.seconds*sampleRate)
      assert.equal(sheet.seconds,JSON.parse(read('data/cinema.json')).screen.seconds)
      assert.deepEqual(sheet.voices.map(([cue])=>cue),sheet.captions.filter(([, ,cue])=>strings[cue]).map(([, ,cue])=>cue))
    }
    let peak=0, energy=0, join=0
    for (const channel of channelData) {
      assert.equal(channel.length,n)
      for(let i=0;i<n;i++) {
        peak=Math.max(peak,Math.abs(channel[i]))
        energy+=channel[i]*channel[i]
      }
      if(record.loop) join=Math.max(join,Math.abs(channel[0]-channel[n-1]))
    }
    const rms=10*Math.log10(energy/n/channelData.length)
    assert.ok(rms>-55&&rms<-7,'invalid average level '+rms)
    assert.ok(peak<=1.01,'clipping '+peak)
    if(file.includes('/loops/')||file.includes('/music/')) {
      assert.ok(record.loop)
      assert.ok(join<.065,'discontinuous join '+join)
      if(music) assert.ok(Math.abs(n-48000*4*60*record.bars/record.tempo_bpm)<1.1)
    }
    if(file==='sounds/fx/fx_vitamins_gulp_01.wav'||file==='sounds/fx/fx_pencil_01.wav') {
      // The pencil releases the short swallow. The original flight take
      // continues well past the pause before Marmalade names the cadet.
      const gulp=file.endsWith('gulp_01.wav')
      const from=gulp?mix.brief_gulp_from_s:mix.brief_pencil_from_s
      const at=gulp?boarding.gulp_s:boarding.pencil_s
      const finish=gulp?boarding.gulp_s+boarding.answer_release_s:boarding.name_s
      const end=gulp?Math.round((from+boarding.pencil_s-at+mix.attack_s)*sampleRate):n
      const cue=channelData[0].subarray(Math.round(from*sampleRate),end)
      const contact=cue.reduce((best,x,i)=>Math.abs(x)>Math.abs(cue[best])?i:best,0)/sampleRate
      assert.ok(contact>mix.brief_foley_fade_s&&at+contact<finish,'Foley missed its action')
      const after=cue.subarray(Math.round((boarding.name_s-at)*sampleRate))
      assert.ok(after.every(sample=>Math.abs(sample)<.01),'Foley covers the call sign')
    }
    if(file.endsWith('/fx_whole_bottle_01.wav')) {
      const {boss:b}=JSON.parse(read('data/flight/act-one.json'))
      const length=JSON.parse(read('data/gags.json')).vitamin_c.beats.boss.seconds
      assert.equal(n,length*sampleRate)
      const audible=(from,to)=>channelData[0].subarray(Math.round(from*sampleRate),Math.round(to*sampleRate))
        .some(value=>Math.abs(value)>.01)
      const end=[0,b.cap_s,b.pour_s,b.cheeks_s,b.hush_s,b.gulp_s,b.eyes_s,length]
      for(let i=0;i<end.length-1;i++)assert.equal(audible(end[i],end[i+1]),end[i]!==b.hush_s)
      const {bottle}=JSON.parse(read('data/audio/act.json'))
      assert.equal(bottle.cap.length,4)
      for(const i of bottle.cap.keys()) {
        const strike=b.cap_s+i*bottle.click_gap_s
        assert.ok(audible(strike,strike+bottle.click_gap_s))
      }
    }
    if(file.includes('rattle_')) {
      let at=0
      for (const [i,s] of pattern.entries()) {
        const next=at+Math.round(s*sampleRate)
        const audible=channelData[0].subarray(at,next).some(sample=>Math.abs(sample)>.01)
        assert.equal(audible,i%2===0,'expected short, short, long')
        at=next
      }
      assert.equal(at,n)
    }
    if(file.includes('/vo/')) {
      const line=strings[record.caption_id]
      assert.ok(line?.caption&&line.speaker)
      const base=line.theater?'theaters/'+line.theater+'/sounds/':'sounds/'
      assert.equal(file,base+line.file+'.ogg')
      assert.ok(Math.abs(duration-line.duration_s)<.01)
      assert.ok(!voices.has(record.caption_id))
      voices.add(record.caption_id)
    }
    if(record.take&&Array.isArray(record.take)) {
      for (const reel of record.take) {
        const original='audio/takes/'+reel+'.wav'
        assert.ok(existsSync(original+'.prov.yaml'))
        if(!cues.has(original)){
          const sha=parse(read(original+'.prov.yaml')).sha256
          const source=readFileSync(original)
          if (source.length<256) assert.ok(source.toString().includes('oid sha256:'+sha))
          else assert.equal(hash(source),sha)
          cues.set(original,sha)
        }
      }
    }
    rows.push({file,duration,rms,peak,join,caption:strings[record.caption_id]?.caption})
  } catch(error) {throw Error(file+' — '+error.message,{cause:error})}
}
await checkBroadcast({strings,voices,rows,wave,decoder,cues})
decoder.free()
for (const [key,line] of Object.entries(strings)) if(line.speaker) assert.ok(voices.has(key),'Missing voice for '+key)
assert.ok(rows.length>0)
console.log(rows.length+' cues · '+voices.size+' captioned lines · '+cues.size+' original reels in use')
console.log('Largest loop step '+Math.max(...rows.map(r=>r.join)).toFixed(4)+', highest peak '+(20*Math.log10(Math.max(...rows.map(r=>r.peak)))).toFixed(1)+' dBFS')

if (process.argv.includes('--audition')) {
  const escape = value => String(value).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;')
  const page = '<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>Fort Loofah • Sound booth</title>'+
    '<style>body{background:#091f2c;color:#f4f0de;font:16px/1.5 system-ui;max-width:1100px;margin:auto;padding:5vw}h1,b{color:#ffb144}section{display:flex;align-items:center;gap:16px;border-top:1px solid #416579;padding:12px 0;flex-wrap:wrap}section div{flex:1;min-width:240px}small{color:#9bc7d3}audio{max-width:100%}</style>'+
    '<h1>Fort Loofah &nbsp; / &nbsp; Sound booth</h1><p>Each cue plays on its own. The loop switch repeats the join. Levels are measured before the flight mix.</p>'+
    rows.map(row=>'<section><div><b>'+escape(row.file.replace(/^sounds\//,''))+'</b><br>'+escape(row.caption??'')+'<br><small>'+row.duration.toFixed(2)+' s &nbsp; '+row.rms.toFixed(1)+' dB RMS &nbsp; '+(20*Math.log10(row.peak)).toFixed(1)+' dB peak</small></div>'+
      '<audio controls preload="none" src="../../'+escape(row.file)+'"></audio><label><input type="checkbox">Loop</label></section>').join('')+
    '<script>for(const row of document.querySelectorAll("section")){const a=row.querySelector("audio");a.onplay=()=>document.querySelectorAll("audio").forEach(b=>{if(b!==a)b.pause()});row.querySelector("input").onchange=e=>a.loop=e.target.checked}</script>'
  const file=resolve('builds/audio/audition.html')
  mkdirSync('builds/audio',{recursive:true})
  writeFileSync(file,page)
  console.log(pathToFileURL(file).href)
}
