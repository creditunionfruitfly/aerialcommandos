// Exercise the packaged player with disposable logbooks. No game-side test
// shortcuts. Pass a URL, a Mac build directory name or omit for dist/web.
import assert from 'node:assert/strict'
import {mkdtempSync,readFileSync,rmSync} from 'node:fs'
import {tmpdir} from 'node:os'
import {join,resolve} from 'node:path'
import {chromium,_electron} from 'playwright'
import {serve} from '../site/serve.mjs'
import {controls,testWindow} from './scenario.mjs'
import {campaignEvents,movieSize} from './interruptions.mjs'

const target=process.argv[2]
const mac=target&&!target.startsWith('http')
const name='Capy Aerial Commandos'
const folder=process.env.EVIDENCE_DIR??'builds/qa/deck'
const config=JSON.parse(readFileSync('data/hud.json'))
const labels=['Campaign','Free Flight','Practice Range','Options','Flight Manual','Extras']
const destinations=['campaign','free','range','options','help','extras']
const local=target?null:await serve()
const profile=mkdtempSync(join(tmpdir(),'capy-title-'))
const base=mac?undefined:target??local.url
const contents=mac?resolve('builds',target,name+'.app/Contents'):undefined
const bytes=mac?movieSize(join(contents,'Resources/app/web/bath-times-over.mp4')):movieSize()

// Use the visible canvas bounds in CSS pixels. The host independently
// chooses the internal rendering resolution and scales incoming coordinates.
async function targets(page) {
  const {x,y,width,height}=await page.locator('#view').boundingBox()
  const fit=Math.min(width/config.sizing_width,height/config.height)
  const [small,large,reference]=config.deck_scale
  const zoom=Math.min(large,Math.max(small,width/fit/reference))
  const [margin,top]=config.deck_origin
  const left=margin*zoom+Math.max(0,width/fit-reference)*config.deck_wide_margin
  const origin=(height/fit-config.height*zoom)/2+top*zoom
  const at=(u,v)=>[x+(left+u*zoom)*fit,y+(origin+v*zoom)*fit]
  return {
    buttons:[
      ...[0,1,2].map(i=>at(config.deck_width/2,(i+.5)*config.deck_ribbon)),
      ...[config.deck_options,config.deck_manual,config.deck_extras].map(([u,v,w])=>at(u+w/2,v+config.deck_tool/2))
    ],
    inactive:[at(config.deck_width/2,config.deck_ribbon),
      ...[.25,.75].map(u=>at(config.deck_width*u,config.deck_offline_y+config.deck_locked/2))]
  }
}

// Standard browser gamepad emulation, including a neutral poll between
// presses. Only the browser fixture supplies a controller, never the app.
async function controller(page,{frames,state}) {
  await page.evaluate(()=>{
    const pad={id:'Deck QA',mapping:'standard',connected:true,index:0,
      buttons:Array.from({length:17},()=>({value:0,pressed:false})),axes:[0,0,0,0]}
    Object.defineProperty(navigator,'getGamepads',{configurable:true,value:()=>[pad]})
  })
  await frames(3)
  try {
    for(const [direction,expected,screen] of [
      [13,'Free Flight'],[[0,1],'Practice Range'],[13,'Options'],
      [14,'Extras'],[[1,0],'Options'],[15,'Flight Manual'],
      [0,'View or edit bindings','help'],[1,'Flight Manual'],[[-1,0],'Options'],
      [12,'Practice Range'],[[0,-1],'Free Flight'],[12,'Campaign']
    ]) {
      for(const down of [true,false]) {
        await page.evaluate(({direction,down})=>{
          const pad=navigator.getGamepads()[0]
          if(Array.isArray(direction))pad.axes=[...(down?direction:[0,0]),0,0]
          else pad.buttons[direction]={value:down?1:0,pressed:down}
        },{direction,down})
        await frames(3)
      }
      const s=await state()
      assert.equal(s.page,screen??'title')
      assert.equal(s.selected,expected,'Pad input '+JSON.stringify(direction))
    }
  } finally { await page.evaluate(()=>{delete navigator.getGamepads}) }
}

// Leave the contact down through two polls. The engine sends the tap on
// release and no longer lists that finger among active contacts.
async function tap(page,[x,y]) {
  await page.evaluate(async({x,y})=>{
    const view=document.querySelector('#view')
    const send=type=>view.dispatchEvent(new PointerEvent(type,{pointerType:'touch',pointerId:9,
      bubbles:true,clientX:x,clientY:y,buttons:type==='pointerdown'?1:0,isPrimary:true}))
    send('pointerdown')
    await new Promise(requestAnimationFrame)
    await new Promise(requestAnimationFrame)
    send('pointerup')
  },{x,y})
}

async function exercise(page,tag,save) {
  const {errors,skipMovie}=campaignEvents(page,bytes,base)
  const input=controls(page,join(folder,tag))
  const {ready,frames,shot,key,select,state,time}=input
  const wait=async(reason,match)=>{
    const until=Date.now()+90000
    do {
      const s=await state()
      if(match(s))return s
      await frames(1)
    }while(Date.now()<until)
    await shot('stalled')
    assert.fail(reason)
  }
  if(!mac)await page.goto(base)
  await ready()
  await page.locator('#cover').waitFor({state:'hidden',timeout:90000})
  const first=await wait('title logbook',s=>s.logbook&&s.page==='title')
  assert.equal(first.savedCampaign,false)
  const {buttons,inactive}=await targets(page)
  // Park on Campaign for a consistent baseline, even if the OS delivered a hover.
  await page.mouse.move(...buttons[0])
  assert.equal((await shot('title')).selected,labels[0])
  await time(90,'title')
  if(!mac)await controller(page,input)
  for(const point of inactive) {
    await page.mouse.click(...point)
    await frames(5)
    assert.equal((await state()).page,'title','Gap or locked entry opened a page')
  }
  for(const [i,point] of buttons.entries()) {
    await page.mouse.move(...point)
    await frames(3)
    assert.equal((await state()).selected,labels[i])
    if(i===2||i===4)await shot('hover-'+destinations[i])
    await page.mouse.click(...point)
    await frames(4)
    assert.equal((await state()).page,destinations[i])
    await key('Escape')
    assert.equal((await state()).selected,labels[i])
  }
  await key('ArrowDown')
  assert.equal((await state()).selected,'Campaign','Offline controls should be skipped')
  await key('ArrowUp')
  await key('ArrowLeft')
  assert.equal((await state()).selected,'Flight Manual')
  await key('ArrowRight')
  assert.equal((await state()).selected,'Extras')
  await tap(page,buttons[3])
  await frames(5)
  assert.equal((await state()).page,'options','Tap used the previous mouse position')
  await key('Escape')
  if(save) {
    // Create a real campaign in this profile. Returning to the menu must
    // replace just the Campaign ribbon and keep its original hit target.
    const skip=async mode=>{
      await page.keyboard.down('q')
      try{await wait('skip '+mode,s=>s.mode!==mode)}
      finally{await page.keyboard.up('q')}
      await frames(3)
    }
    await select('Campaign')
    assert.equal((await state()).selected,'New Campaign')
    await key('Enter')
    if((await state()).mode==='opening') {
      await wait('movie started',s=>s.mode==='opening'&&s.sceneSeconds>1)
      await skipMovie('campaign skip',()=>skip('opening'))
    }
    await wait('briefing',s=>s.mode==='briefing')
    await skip('briefing')
    const home=async()=>{
      await wait('campaign playable',s=>s.mode==='easy'&&s.viewReady&&s.campaign)
      await key('Escape')
      await select('Return to title')
      await wait('saved campaign',s=>s.page==='title'&&s.savedCampaign)
    }
    await home()
    await page.mouse.move(...buttons[0])
    assert.equal((await shot('title-continue')).selected,'Campaign')
    await page.mouse.click(...buttons[0])
    await frames(5)
    assert.equal((await shot('campaign-continue')).selected,'Continue')
    await key('Enter')
    await home()
  }
  assert.deepEqual(errors,[])
  console.log(tag,'passed title navigation, inactive areas, mouse and simulated touch',
    mac?'':'and simulated gamepad',save?'with Continue':'')
}

let client
try {
  if(mac) {
    const executablePath=join(contents,'MacOS',name)
    client=await _electron.launch({executablePath,args:['--user-data-dir='+profile,'--mute-audio'],timeout:90000})
    // Close only this disposable profile even if an assertion fails mid-flight.
    await client.evaluate(({dialog})=>{dialog.showMessageBoxSync=()=>1})
    await exercise(await testWindow(client),'app',true)
  } else {
    client=await chromium.launch({channel:'chromium'})
    for(const [tag,width,height,deviceScaleFactor] of [['narrow',960,720,1],['wide',1536,864,2]]) {
      const page=await client.newPage({viewport:{width,height},deviceScaleFactor})
      await exercise(page,tag,tag==='wide')
      await page.close()
    }
  }
} finally {
  await client?.close()
  local?.server.close()
  rmSync(profile,{recursive:true,force:true})
}
