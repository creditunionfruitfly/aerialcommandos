// The editorial stems are never part of the first download. On CI check the
// exact LFS object identifiers without fetching an entire recording session.
import {strict as assert} from 'node:assert'
import {readFileSync,readdirSync} from 'node:fs'
import {createHash} from 'node:crypto'
import {parse} from 'yaml'

const read = file=>readFileSync(file, 'utf8')
function checkFile(file) {
  const note=parse(read(file+'.prov.yaml'))
  const bytes=readFileSync(file)
  if(bytes.length<256 && bytes.toString().startsWith('version https://git-lfs.github.com/')) {
    assert.ok(bytes.toString().includes('oid sha256:'+note.sha256+'\n'),file+' uses an unexpected LFS pointer')
    return [note,null]
  }
  assert.equal(createHash('sha256').update(bytes).digest('hex'),note.sha256,file+' differs from its sidecar')
  return [note,bytes]
}

export async function checkBroadcast({strings,voices,rows,wave,decoder,cues:reels}){
  const sheet=JSON.parse(read('data/audio/keys.json'))
  const reelSet=new Set(Object.values(sheet.takes).map(([name])=>'keys_'+name))
  for(const reel of reelSet){
    const file='audio/takes/'+reel+'.wav'
    checkFile(file)
    reels.set(file, true)
  }
  const folder='audio/film/'
  for(const item of readdirSync(folder).filter(name=>/\.(ogg|wav)$/.test(name))){
    const file=folder+item
    const [note,bytes]=checkFile(file)
    assert.ok(note.take.length>0 && note.take.every(reel=>reelSet.has(reel)),file)
    const caption=strings[note.caption_id]
    if(note.caption_id){
      assert.ok(!voices.has(note.caption_id)&&note.caption_id.startsWith('film.keys.'))
      assert.equal(caption.file+'.ogg',file)
      assert.equal(caption.speaker,note.character)
      assert.equal(Math.round(caption.duration_s*sheet.rate),note.samples)
      voices.add(note.caption_id)
    }
    if(!bytes)continue
    const {sampleRate,channelData,errors}=file.endsWith('.wav')?wave(bytes):await decoder.decodeFile(bytes)
    assert.equal(sampleRate,sheet.rate,file)
    assert.equal(errors?.length??0,0,file)
    assert.equal(channelData.length,/^(amb_|mus_|loop_keys_fan)/.test(item)?2:1,file)
    let power=0,peak=0,join=0
    for(const channel of channelData){
      assert.equal(channel.length,note.samples,file)
      if(note.loop)join=Math.max(join,Math.abs(channel[0]-channel.at(-1)))
      for(const x of channel){peak=Math.max(peak,Math.abs(x));power+=x*x}
    }
    const rms=10*Math.log10(power/(note.samples*channelData.length))
    assert.ok(peak<=1 && join<.065 && rms>-55 && rms<-7,file+' film stem levels')
    rows.push({file,duration:note.samples/sampleRate,rms,peak,join,caption:caption?.caption})
  }
  const cues=read('film/out/meanwhile-in-the-keys.en.vtt').trim().split(/\r?\n\r?\n/)
  assert.equal(cues.shift(),'WEBVTT')
  assert.equal(cues.length,sheet.captions.length)
  const series=new Map()
  const stamp=seconds=>new Date(seconds*1000).toISOString().slice(11,23)
  let last=0
  for(const [i,[start,end,key]] of sheet.captions.entries()){
    const [times,...body]=cues[i].split(/\r?\n/)
    assert.equal(times,stamp(start)+' --> '+stamp(end))
    assert.ok(last<=start && start<end && end<=sheet.seconds)
    last=end
    const text=body.join(' ')
    if(strings[key]){
      const tag=strings[key].speaker+': '
      assert.ok(text.startsWith(tag))
      series.set(key,[...(series.get(key)??[]),text.slice(tag.length)])
    }else assert.equal(text,key)
  }
  for(const [,id,t] of sheet.voices){
    assert.equal(series.get(id).join(' '),strings[id].caption)
    assert.ok(voices.has(id))
    assert.ok(sheet.captions.some(([at,,key])=>key===id&&at===t))
  }
}
