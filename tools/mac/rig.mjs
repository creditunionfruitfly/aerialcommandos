// Capture consecutive WebGPU frames from the packaged player. The screenshot APIs can skip a frame.
import {strict as assert} from 'node:assert'
import {mkdtempSync,rmSync,writeFileSync,mkdirSync} from 'node:fs'
import {resolve,join} from 'node:path'
import {tmpdir} from 'node:os'
import {_electron} from 'playwright'
import {controls,events} from '../qa/scenario.mjs'
const milestone=process.argv[2]??'M1'
const appName='Capy Aerial Commandos'
const executablePath=resolve('builds',milestone,appName+'.app/Contents/MacOS',appName)
const preset=process.argv[3]??'auto'
const sweep=process.argv.includes("--transitions")
const folder=process.env.EVIDENCE_DIR??resolve('builds',milestone,'rig-'+preset)
const profile=mkdtempSync(join(tmpdir(),'capy-rig-'))
const app=await _electron.launch({executablePath,args:['--user-data-dir='+profile],timeout:90000})
try {
  const page=await app.firstWindow()
  const failures=events(page)
  const {key,ready,shot,frames,time}=controls(page,folder)
  page.on('requestfailed',r=>console.log('failure at',Date.now(),r.url(),r.headers().range,r.failure()))
  page.on('response',r=>{if(r.url().includes('.pages'))console.log('page response',r.status(),r.request().headers().range,r.headers()['content-range'])})
  console.log((await ready()).resolution)
  if(preset!=='auto') await page.evaluate(x=>{
    const e=document.querySelector('#tier')
    e.value=x
    e.dispatchEvent(new Event('change'))
  },preset)
  await key('Space')
  await frames(65)
  if(!sweep)await time(180,'depart')
  await shot('depart')
  const series=async (name,n,control)=>{
    mkdirSync(join(folder,name),{recursive:true})
    if(control)await page.keyboard.down(control)
    const shots=await page.evaluate(async ([count,small])=>{
      const canvas=document.querySelector('#view')
      const pixels=[]
      // Copy on the same animation callback, before the composited frame is retired.
      for(let i=0;i<count;i++){
        await new Promise(r=>requestAnimationFrame(r))
        const image=document.createElement('canvas')
        image.width=small?Math.min(canvas.width,960):canvas.width
        image.height=Math.round(image.width*canvas.height/canvas.width)
        image.getContext('2d').drawImage(canvas,0,0,image.width,image.height)
        pixels.push([game.frames,image])
      }
      return pixels.map(([tick,c])=>[tick,c.toDataURL('image/png').split(',')[1]])
    },[n,sweep])
    if(control)await page.keyboard.up(control)
    const numbers=[]
    for(const [n,png] of shots){
      numbers.push(n)
      writeFileSync(join(folder,name,String(n).padStart(6,'0')+'.png'),Buffer.from(png,'base64'))
    }
    console.log(name,numbers)
    assert.equal(numbers.at(-1)-numbers[0]+1,shots.length)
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
