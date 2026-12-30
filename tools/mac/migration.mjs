// Write real saves with the previous app. Let the new version read and
// replace them through the pilot menu in the same disposable profile.
import assert from 'node:assert/strict'
import {mkdtempSync,rmSync} from 'node:fs'
import {tmpdir} from 'node:os'
import {join,resolve} from 'node:path'
import {_electron} from 'playwright'
import {controls,events,testWindow} from '../qa/scenario.mjs'

const [previous,current]=process.argv.slice(2)
assert.ok(previous&&current&&previous!==current,'Supply the M2 and M3 test bundle folders')
const profile=mkdtempSync(join(tmpdir(),'capy-upgrade-'))
const folder=process.env.EVIDENCE_DIR??'builds/qa/migration'
const title='Capy Aerial Commandos'
let prior,bookmark
async function play(milestone,pass) {
  const executablePath=resolve('builds',milestone,title+'.app/Contents/MacOS',title)
  const app=await _electron.launch({executablePath,args:['--user-data-dir='+profile,'--mute-audio'],timeout:90000})
  try {
    const page=await testWindow(app)
    const errors=events(page)
    const {ready,frames,key,select,state,shot}=controls(page,join(folder,pass))
    const wait=async (what,ok)=>{
      const end=Date.now()+90000
      while(Date.now()<end) {
        const s=await state()
        if(ok(s))return s
      }
      await shot('stalled')
      assert.fail('Expected '+what)
    }
    const home=async()=>{
      await key('Escape')
      await select('Return to title')
      await wait('title',s=>s.page==='title')
      await frames(25)
    }
    const flying=()=>wait('flight',s=>s.mode==='easy'&&s.viewReady)
    await ready()
    const initial=await wait('logbook',s=>s.logbook)
    console.log(pass,initial.commit,initial.savedCampaign,initial.bookmark)
    assert.equal(initial.savedCampaign,pass!=='write')
    assert.equal(initial.bookmark,pass!=='write')
    if(pass==='write') {
      prior=initial.commit
      assert.equal(initial.aircraft,undefined)
      await select('Campaign')
      await select('New Campaign')
      await wait('boarding',s=>s.mode==='briefing'&&s.sceneSeconds>0)
      await page.keyboard.down('q')
      try {await flying()} finally {await page.keyboard.up('q')}
      await home()
      await select('Free Flight')
      await select('Florida chart')
      await key('ArrowRight')
      await select('Start here')
      await flying()
      await frames(25)
      await key('Escape')
      bookmark=await shot('bookmarked')
      assert.ok(bookmark.destination>0&&bookmark.origin.some(Boolean))
      await select('Return to title')
      await wait('both entries',s=>s.page==='title'&&s.savedCampaign&&s.bookmark)
      await frames(30)
    } else {
      assert.notEqual(initial.commit,prior)
      await select('Campaign')
      await select('Continue')
      const mission=await flying()
      assert.ok(mission.campaign&&mission.grounded)
      assert.equal(mission.aircraft,'Tangent')
      await home()
      await select('Free Flight')
      await select('Resume flight')
      const free=await flying()
      assert.equal(free.destination,bookmark.destination)
      assert.equal(free.aircraft,'Tangent')
      assert.equal(free.visibleAircraft,1)
      assert.equal(free.mountedOranges+free.mountedMissiles,0)
      // The approach is due north at constant height. The game has already
      // advanced by several frames on return from the menu.
      assert.equal(free.position[0],bookmark.position[0])
      assert.equal(free.position[1],bookmark.position[1])
      assert.ok(free.position[2]<=bookmark.position[2])
      await shot('restored')
      await home()
    }
    assert.deepEqual(errors,[])
  } finally {
    await app.evaluate(({dialog})=>{dialog.showMessageBoxSync=()=>1}).catch(()=>{})
    await app.close()
  }
}
try {
  await play(previous,'write')
  await play(current,'migrate')
  await play(current,'reopen')
  console.log('Campaign and Free Flight survived upgrade and restart')
} finally {
  rmSync(profile,{recursive:true,force:true})
}
