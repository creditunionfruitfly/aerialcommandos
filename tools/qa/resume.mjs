// Return through the real pause menu and reload the saved logbook. Only
// the HTTP test can hold the selected line. Electron uses its own handler.
import {strict as assert} from 'node:assert'

export async function checkRadioResume(page,controls,point,line,installed,rate) {
  const {state,select,shot,key,frames,ready}=controls
  const name=line.file.split('/').at(-1)
  const file='**/audio-'+name+'-*.ogg'
  const hasVoice=s=>s.sound.voices.some(v=>v.sound===line.file&&v.heard)
  const caption=s=>s.caption?.includes(line.caption)
  const length=Math.round(line.duration_s*rate)
  const wait=async test=>{
    const end=Date.now()+60000
    while(Date.now()<end) {
      const s=await state()
      if(test(s))return s
      assert.ok(!s.regionalSoundFailures,'Regional audio did not load')
      await frames(1)
    }
    throw Error('Radio resume timed out for '+name)
  }

  for(const test of installed?['local']:['pause','late']) {
    await key('Escape')
    await select('Return to title')
    await frames(45)
    await page.reload()
    await ready()
    const saved=await wait(s=>s.logbook&&s.page==='title')
    assert.equal(saved.savedMission,point.savedMission)
    assert.equal(saved.savedBeat,point.savedBeat)
    assert.equal(saved.savedSection,point.savedSection)
    assert.equal(saved.savedStation,point.savedStation)
    assert.equal(saved.briefPending,false)
    const hold=Promise.withResolvers()
    let queued=false
    const block=async route=>{
      queued=true
      await hold.promise
      await route.continue()
    }
    if(!installed)await page.route(file,block)
    try {
      await select('Campaign')
      if(point.outbound) {
        const menu=await wait(s=>s.page==='campaign'&&s.menuHint)
        assert.ok(menu.menuHint.includes('TAIL'),menu.menuHint)
        assert.ok(menu.menuHint.includes((point.savedStation+1)+'/'),menu.menuHint)
        await shot('checkpoint-'+test)
      }
      await select('Continue')
      const start=await wait(s=>s.mode==='easy'&&s.viewReady)
      assert.equal(start.mission,point.mission)
      assert.equal(start.beat,point.beat)
      assert.equal(start.outbound,point.outbound)
      assert.equal(start.station,point.station)
      assert.ok(caption(start),'Order not visible on cold start')
      if(!installed) {
        const delayed=await wait(s=>queued&&s.ticks-start.ticks>=length/(test==='pause'?3:1))
        assert.ok(!hasVoice(delayed))
        if(test==='pause') {
          await key('Escape')
          assert.equal((await state()).mode,'paused')
        } else {
          await wait(s=>!caption(s))
        }
        const download=page.waitForResponse(file)
        hold.resolve()
        const response=await download
        assert.equal(response.status(),200)
        await response.finished()
        if(test==='late') {
          const after=(await state()).ticks
          await wait(s=>{
            assert.ok(!hasVoice(s)&&!caption(s),'Expired order played after download')
            return s.ticks-after>length
          })
          console.log('Expired voice stayed silent',name)
          continue
        }
        await frames(20)
        assert.ok(!hasVoice(await state()),'Order played over the pause menu')
        await key('Escape')
      }
      const heard=await wait(s=>{
        assert.ok(caption(s),'Order expired without speech')
        return hasVoice(s)
      })
      await shot('continued-'+test)
      const over=await wait(s=>!caption(s))
      const received=over.ticks-heard.ticks
      assert.ok(received>=length,'Caption did not last through the resumed line')
      console.log('Cold Continue',test,name,received,'caption ticks from first sound')
    } finally {
      hold.resolve()
      if(!installed)await page.unroute(file,block)
    }
  }
}
