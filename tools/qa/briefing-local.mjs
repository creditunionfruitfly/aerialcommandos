// Use the installed browser, including Safari, without enabling remote control.
// Only this throwaway loopback copy includes the measuring script.
import {constants,cpSync,mkdtempSync,readFileSync,rmSync,writeFileSync} from 'node:fs'
import {tmpdir} from 'node:os'
import {join} from 'node:path'
import {record,report} from './briefing.mjs'
import {serve} from '../site/serve.mjs'

async function measure(options) {
  const panel=document.createElement('pre')
  panel.style.cssText='position:fixed;left:4%;top:4%;max-width:92%;max-height:92%;overflow:auto;padding:1em;'+
    'background:#132333;color:white;z-index:2147483647;font:14px/1.6 monospace'
  function show(message) {
    panel.textContent=message
    document.body.append(panel)
  }
  try {
    while(!window.game||game.state!=='playing'||game.frames<6){
      if(window.game?.state==='failed')throw Error(game.error)
      await new Promise(r=>requestAnimationFrame(r))
    }
    const titleMs=Math.round(performance.now())
    // Wait on the menu before pressing Enter. The key must be a real input
    // to keep the browser's own audio and fullscreen policies in force.
    while((await game.snapshot()).game.selected!=='New Campaign'){
      await new Promise(r=>setTimeout(r,options.probeMs))
    }
    show('Press Enter for New Campaign. Keep this tab visible until the runway results appear.')
    await new Promise(resolve=>{
      const start=e=>{
        if(e.key!=='Enter'||e.repeat)return
        window.removeEventListener('keydown',start,true)
        resolve()
      }
      window.addEventListener('keydown',start,true)
    })
    panel.remove()
    const sample=await record(options)
    const summary=report(sample)
    const {film}=summary
    const ms=n=>n===null?'unavailable':n+' ms'
    const out=['New Campaign    '+sample.states.find(s=>s.commit)?.commit.slice(0,10),
      'Viewport    '+sample.viewport.join(' × '),
      'Title '+ms(titleMs)+'    First motion '+ms(summary.firstMotionMs)]
    if(film.outcome!=='absent')out.push('Film '+film.outcome+'    Buffer waits '+ms(film.waitingMs),
      'Film to first moving shot    '+ms(film.handoffMs))
    out.push('Scene              FPS    p95 ms    max ms')
    for(const [scene,g] of Object.entries(summary.groups)){
      out.push(scene.padEnd(16)+g.fps.toFixed(2).padStart(6)+
        g.p95.toFixed(2).padStart(10)+g.max.toFixed(2).padStart(10))
    }
    show(out.join('\n')+'\n')
    const link=document.createElement('a')
    link.download='briefing.json'
    link.textContent='Save timing details locally'
    link.style.color='#63dfe6'
    link.href=URL.createObjectURL(new Blob([JSON.stringify({summary,titleMs,...sample})],{type:'application/json'}))
    panel.append(link)
  } catch(error) { show(String(error)) }
}

export function instrument(html,options) {
  if(![options.probeMs,options.flightMs].every(n=>Number.isFinite(n)&&n>0))throw Error('Invalid timing')
  const mark='</body>'
  if(!html.includes(mark))throw Error('Missing player body')
  return html.replace(mark,()=>
    '<script type="module">\n'+record+'\n'+report+'\n('+measure+')('+JSON.stringify({probeMs:options.probeMs,flightMs:options.flightMs})+')\n</script>\n'+mark)
}

if(import.meta.main) {
  const {briefing_probe_ms:probeMs,runway_sample_ms:flightMs}=JSON.parse(readFileSync('data/measurement.json'))
  const dir=mkdtempSync(join(tmpdir(),'capy-briefing-'))
  process.once('exit',()=>rmSync(dir,{recursive:true,force:true}))
  for(const signal of ['SIGINT','SIGTERM'])process.once(signal,()=>process.exit(0))
  cpSync('dist/web',dir,{recursive:true,mode:constants.COPYFILE_FICLONE})
  const index=join(dir,'index.html')
  writeFileSync(index,instrument(readFileSync(index,'utf8'),{probeMs,flightMs}))
  const {url}=await serve(0,dir)
  console.log('Open',url,'in a fresh window. Choose Campaign and wait for the Enter prompt.')
}
