// Check the isolated campaign player's voice and caption evidence. Running
// this module directly also measures the saved 48 kHz WebM mixer recordings.
import assert from 'node:assert/strict'
import {spawnSync} from 'node:child_process'
import {readFileSync} from 'node:fs'
import {join} from 'node:path'

const json=path=>JSON.parse(readFileSync(path))
const spoken=new Map(Object.values(json('data/strings.json'))
  .filter(line=>line?.file?.startsWith('vo/'))
  .map(line=>[line.file,line.speaker+': '+line.caption]))

export function checkVoices({heard,words,skips}) {
  assert.equal(skips,0,'Mixer skipped a sound')
  const captions=new Set(words.filter(line=>line.includes(': ')))
  for(const file of heard) {
    if(!file.startsWith('vo/'))continue
    assert.ok(spoken.has(file),'Unknown voice '+file)
    assert.ok(captions.delete(spoken.get(file)),'Missing caption for '+file)
  }
  assert.deepEqual([...captions],[],'Caption without a matching voice')
}

// Each recorder starts a new clock. Rebase from decoded sample counts
// before concatenation so pauses at debrief do not enter the measurement.
function meter(files,seconds) {
  const inputs=files.flatMap(file=>['-threads','1','-i',file])
  const clocks=files.map((_,i)=>`[${i}:a]asetpts=N/SR/TB[r${i}];`).join('')
  const sequence=files.map((_,i)=>`[r${i}]`).join('')
  const trim=seconds?`,atrim=end=${seconds}`:''
  const graph=clocks+sequence+`concat=n=${files.length}:v=0:a=1${trim},ebur128=peak=true:framelog=verbose[m]`
  const run=spawnSync('ffmpeg',['-hide_banner','-nostats','-nostdin','-xerror',
    '-filter_complex_threads','1','-progress','pipe:1',...inputs,
    '-filter_complex',graph,'-map','[m]','-f','null','-'],{encoding:'utf8'})
  if(run.error)throw run.error
  assert.equal(run.status,0,run.stderr)
  const end=[...run.stdout.matchAll(/out_time_us=(\d+)/g)].at(-1)
  assert.ok(end,'Missing end time from FFmpeg')
  const summary=run.stderr.split('Summary:').at(-1)
  function read(pattern) {
    const value=Number(summary.match(pattern)?.[1])
    assert.ok(Number.isFinite(value),summary)
    return value
  }
  return {
    seconds:Math.round(Number(end[1])/10000)/100,
    lufs:read(/\bI:\s*([-\d.]+) LUFS/),
    truePeakDb:read(/\bPeak:\s*([-\d.]+) dBFS/),
    rangeLu:read(/\bLRA:\s*([-\d.]+) LU/)
  }
}

if(import.meta.main) {
  const dir=process.argv[2]??'builds/qa/act'
  const report={},files=[]
  for(const id of ['m01','m02','m03','m04','m05']) {
    const chapter=json(join(dir,id+'.json'))
    checkVoices(chapter)
    const file=join(dir,id+'-mix.webm')
    files.push(file)
    report[id]={voices:chapter.heard.filter(f=>spoken.has(f)).length,
      samplePeak:chapter.mixPeak,...meter([file])}
  }
  report.all=meter(files)
  // House measurement in docs/sound-bible.md. The short approaches can
  // finish in less than ten minutes, so identify the full-act result separately.
  if(report.all.seconds>=600)report.first10min=meter(files,600)
  console.log(JSON.stringify(report,null,2))
}
