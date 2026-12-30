// Two northbound Easy passes. On the first, hold the actual canvas frames
// until the pullout is over. On the second observe only display cadence
// between the start and end snapshots of each measurement.
import assert from 'node:assert/strict'
import {writeFileSync} from 'node:fs'
import {join} from 'node:path'
import {blankFrames} from './compositor.mjs'
import {controls} from './scenario.mjs'

export async function detailPass(page,folder,config,route,pin,wait,restart) {
  const {state,time}=controls(page,folder)
  const {id,entry_ticks,high_m,pull_m,low_m,exit_m}=route
  const report={id,commit:(await state()).commit}
  const save=()=>writeFileSync(join(folder,'flight.json'),JSON.stringify(report,null,2)+'\n')
  const hold=async(key,flight)=>{
    await page.keyboard.down(key)
    try {await flight()}
    finally {await page.keyboard.up(key)}
  }
  const fly=async images=>{
    const run={stages:[],minimumObserved_m:Infinity}
    report[images?'capture':'timing']=run
    let last
    const check=s=>{
      assert.ok(s.mode==='easy'&&!s.campaign&&!s.range&&!s.bailed&&!s.landed&&!s.grounded,id+' flight interrupted')
      assert.equal(s.guesses,0,id+' camera')
      assert.equal(s.misses,0,s.lastMiss)
      assert.ok(s.resident>1,id+' missing local terrain')
      run.minimumObserved_m=Math.min(run.minimumObserved_m,s.position[1])
      assert.ok(s.position[1]>=low_m[0],id+' below safe height at tick '+s.ticks)
      if(last) {
        assert.equal(s.destination,last.destination)
        assert.ok(s.ticks>=last.ticks&&s.position[2]<=last.position[2],id+' rescue or backwards jump')
      }
      last=s
      const {ticks,position,climb_rad,speed_mps,tier,resident,tileRevision,groundRevision,activeTile,acceptedTile}=s
      return {ticks,position,climb_rad,speed_mps,tier,resident,tileRevision,groundRevision,activeTile,acceptedTile,
        guesses:s.guesses,misses:s.misses,bailed:s.bailed,camera:s.camera}
    }
    const reach=(label,ok)=>wait(id+' '+label,s=>{check(s);return ok(s)})
    const stage=async(name,at)=>{
      const row={name}
      run.stages.push(row)
      if(images) {
        const shot=await images.evaluate(async list=>{
          const s=(await game.snapshot()).game
          const view=document.getElementById('view')
          const image=document.createElement('canvas')
          image.width=view.width
          image.height=view.height
          image.getContext('2d',{alpha:false}).drawImage(view,0,0)
          list.push(image)
          return s
        })
        assert.ok(shot.viewReady,id+' '+name+' not presented')
        row.from=check(shot)
      } else {
        row.from=check(at)
        const {raw,...sample}=await time(route.window_frames??config.window_frames,name)
        row.sample=sample
        row.to=check(await state())
        assert.ok(row.to.ticks>row.from.ticks&&sample.frames>0,id+' stalled at '+name)
      }
      if(name==='near') {
        const [x,y,z]=row.from.position
        const inside=(value,[min,max])=>value>=min&&value<=max
        assert.ok(inside(y,low_m)&&inside(x-pin[0],route.east_m)&&inside(z-pin[1],route.south_m),
          id+' missed low pass at '+[x-pin[0],y,z-pin[1]].map(n=>n.toFixed(1)))
      }
    }
    run.start=check(await state())
    if(route.left_ticks) {
      const turn=await reach('set up',s=>s.ticks>=route.left_at)
      await hold('a',()=>reach('turn west',s=>s.ticks>=turn.ticks+route.left_ticks))
    }
    run.descent=check(await reach('line',s=>s.viewReady&&s.ticks>=entry_ticks))
    await hold('w',async()=>{
      await stage('high',await reach('descent',s=>s.viewReady&&s.position[1]<=high_m))
      assert.ok(last.position[1]>pull_m,id+' missed the pull point')
      run.pull=check(await reach('pull',s=>s.position[1]<=pull_m))
    })
    await hold('s',async()=>{
      await stage('middle',await reach('recovery',s=>s.viewReady))
      await stage('near',await reach('near',s=>s.viewReady&&s.climb_rad>=config.near_angle_rad))
      run.exit=check(await reach('climb',s=>s.viewReady&&s.position[1]>=exit_m&&s.climb_rad>0))
    })
    await stage('climb',await reach('level',s=>s.viewReady&&s.climb_rad<=config.level_angle_rad))
    const [high,middle,near]=run.stages.map(s=>s.from.position[1])
    assert.ok(high>middle&&middle>near&&run.exit.position[1]>near,id+' incomplete descent and climb')
  }
  const images=await page.evaluateHandle(()=>[])
  try {
    await fly(images)
    const png=await images.evaluate(list=>list.map(image=>image.toDataURL().split(',')[1]))
    for(const [i,row] of report.capture.stages.entries())
      writeFileSync(join(folder,row.name+'.png'),Buffer.from(png[i],'base64'))
    assert.deepEqual(await blankFrames(page,png,'image/png'),[],id+' missing scenery')
  } finally {
    await images.dispose()
    save()
  }
  await restart()
  try {await fly(null)}
  finally {save()}
  return report
}
