// Capture consecutive WebGPU frames from the packaged player. The screenshot APIs can skip a frame.
import {strict as assert} from 'node:assert'
import {mkdtempSync,rmSync,writeFileSync,mkdirSync} from 'node:fs'
import {resolve,join} from 'node:path'
import {tmpdir} from 'node:os'
import {_electron} from 'playwright'
import {aircraft,controls,events,testWindow} from '../qa/scenario.mjs'
const milestone=process.argv[2]??'M1'
const appName='Capy Aerial Commandos'
const executablePath=resolve('builds',milestone,appName+'.app/Contents/MacOS',appName)
const preset=process.argv[3]??'auto'
const sweep=process.argv.includes("--transitions")
const pick=process.argv.find(v=>v.startsWith('--aircraft='))
const id=pick?.slice('--aircraft='.length)??'tangent'
const planeName=aircraft.find(([,key])=>key===id)?.[0]
assert.ok(planeName,'Unknown aircraft '+id)
const folder=process.env.EVIDENCE_DIR??resolve('builds',milestone,'rig-'+preset+(pick?'-'+id:''))
const profile=mkdtempSync(join(tmpdir(),'capy-rig-'))
const app=await _electron.launch({executablePath,args:['--user-data-dir='+profile,'--mute-audio'],timeout:90000})
try {
  const page=await testWindow(app)
  const failures=events(page)
  const {key,ready,shot,frames,time,state,select,chooseAircraft}=controls(page,folder)
  page.on('requestfailed',r=>console.log('failure at',Date.now(),r.url(),r.headers().range,r.failure()))
  page.on('response',r=>{if(r.url().includes('.pages'))console.log('page response',r.status(),r.request().headers().range,r.headers()['content-range'])})
  console.log((await ready()).resolution)
  const profiles=['auto','low','medium','high','cinematic']
  const index=profiles.indexOf(preset)
  assert.ok(index>=0,'Unknown profile '+preset)
  if(index) {
    // Drive the player's own controls, including the four-sample pipeline.
    await select('Options')
    await select('Graphics')
    assert.equal((await state()).selected,'Preset')
    // A pipeline rebuild can outlast the key press. Wait for the chosen
    // view to draw before sending another change to the same row.
    const turn=async (button,i)=>{
      await key(button)
      const end=Date.now()+90000
      let s
      do {
        s=await state()
        if(s.viewReady&&s.tier===Math.min(i-1,2)&&s.samples===(i===4?4:1))break
      } while(Date.now()<end)
      console.log('Preset',profiles[i],s.tier,s.samples,s.viewReady)
      assert.ok(s.viewReady&&s.tier===Math.min(i-1,2)&&s.samples===(i===4?4:1))
      await frames(3)
    }
    if(preset==='cinematic')await turn('ArrowLeft',index)
    else for(let i=1;i<=index;i++)await turn('ArrowRight',i)
    await frames(15)
    const profile=await shot('graphics')
    assert.equal(profile.tier,Math.min(index-1,2))
    assert.equal(profile.samples,preset==='cinematic'?4:1)
    await key('Escape')
    await key('Escape')
    assert.equal((await state()).page,'title')
  }
  if(pick) {
    await select('Free Flight')
    await chooseAircraft(planeName)
    await select('Air start')
  } else await key('Space')
  await frames(65)
  if(!sweep)await time(180,'depart')
  const departure=await shot('depart')
  assert.equal(departure.mode,'easy')
  assert.equal(departure.aircraft,planeName)
  assert.equal(departure.visibleAircraft,1)
  assert.equal(departure.guesses,0)
  assert.equal(departure.samples,preset==='cinematic'?4:1)
  if(index)assert.equal(departure.tier,Math.min(index-1,2))
  const series=async (name,n,control)=>{
    mkdirSync(join(folder,name),{recursive:true})
    if(control)await page.keyboard.down(control)
    const shots=await page.evaluate(async ([count,small])=>{
      const view=document.querySelector('#view')
      const held=document.querySelector('#held-view')
      const pixels=[]
      // The display can refresh while an Auto change prepares the next
      // view. Only copy newly submitted frames, before the image is retired.
      const start=performance.now()
      let last=game.frames
      while(pixels.length<count){
        await new Promise(r=>requestAnimationFrame(r))
        if(game.state==='failed')throw Error(game.error)
        if(performance.now()-start>90000)throw Error('Stopped at frame '+last)
        if(game.frames===last)continue
        last=game.frames
        // Measure the same surface the compositor shows through an Auto switch.
        const canvas=held&&!held.hidden?held:view
        const image=document.createElement('canvas')
        image.width=small?Math.min(canvas.width,960):canvas.width
        image.height=Math.round(image.width*canvas.height/canvas.width)
        image.getContext('2d').drawImage(canvas,0,0,image.width,image.height)
        pixels.push([game.frames,image,canvas===held])
      }
      return pixels.map(([tick,c,held])=>[tick,c.toDataURL('image/png').split(',')[1],held])
    },[n,sweep])
    if(control)await page.keyboard.up(control)
    const numbers=[]
    for(const [n,png,held] of shots){
      if(held)console.log(name,'held during rebuild',n)
      numbers.push(n)
      writeFileSync(join(folder,name,String(n).padStart(6,'0')+'.png'),Buffer.from(png,'base64'))
    }
    console.log(name,numbers)
    assert.ok(numbers.every((value,i)=>value===numbers[0]+i),'A submitted frame was missed')
  }
  for(const name of ['cockpit','pilot','chase']){
    if(sweep) {
      await series('to-'+name,32,'z')
      await shot(name)
      continue
    }
    await key('z')
    await frames(35)
    await shot(name)
    await series(name,9)
    await series(name+'-bank',9,'d')
    await frames(15)
  }
  assert.deepEqual(failures,[])
} finally {
  await app.close()
  rmSync(profile,{recursive:true,force:true})
}
