// Enter from the frozen chart photograph, back in Easy at the offshore start.
// Image copies are outside the timing run. Keep the actual game camera and sky.
import assert from 'node:assert/strict'
import {mkdirSync,writeFileSync} from 'node:fs'
import {join} from 'node:path'
import {blankFrames} from './compositor.mjs'

export async function bankOverWater(page,folder,run,wait) {
  const hold=async(key,until)=>{
    await page.keyboard.down(key)
    try {return await until()}
    finally {await page.keyboard.up(key)}
  }
  const pull=await hold('w',()=>wait('over water',s=>s.position[1]<=run.pull_m))
  await hold('s',()=>wait('pull out',s=>s.ticks>=pull.ticks+run.recovery_ticks))
  const result=await hold('d',()=>page.evaluate(async config=>{
    const view=document.getElementById('view')
    const images=[],picks=[]
    let low=Infinity,last=-1,i=0
    const start=performance.now()
    while(i<config.headings.length){
      if(performance.now()-start>config.timeout_ms)throw Error('Did not finish the turn')
      const s=(await game.snapshot()).game
      if(s.misses||s.guesses||s.mode!=='easy')throw Error('Camera cut or missed tile over water')
      low=Math.min(low,s.position[1])
      const angle=s.heading_rad*180/Math.PI
      if(!s.viewReady||s.ticks===last||angle<config.headings[i])continue
      const surface=document.createElement('canvas')
      surface.width=view.width
      surface.height=view.height
      surface.getContext('2d',{alpha:false}).drawImage(view,0,0)
      images.push(surface)
      picks.push({target:config.headings[i++],angle,ticks:s.ticks,position:s.position,
        bank:s.bank_rad,shifts:s.shifts,frame:game.frames})
      last=s.ticks
    }
    return {low,picks,images:images.map(c=>c.toDataURL().split(',')[1])}
  },run))
  const {images,picks,low}=result
  mkdirSync(folder,{recursive:true})
  for(const [i,p] of picks.entries())
    writeFileSync(join(folder,'turn-'+String(p.target).padStart(3,'0')+'.png'),Buffer.from(images[i],'base64'))
  writeFileSync(join(folder,'flight.json'),JSON.stringify({low,picks},null,2)+'\n')
  console.log('Bank through sun',picks.length,'pictures, lowest height',low.toFixed(1),'m')
  assert.equal(picks.length,run.headings.length)
  assert.deepEqual(await blankFrames(page,images,'image/png'),[],'Missing surface during the turn')
  assert.ok(low>0&&low<run.ceiling_m,'Expected a low pass')
  assert.ok(picks.some(p=>p.bank>0),'Expected a right bank')
}
