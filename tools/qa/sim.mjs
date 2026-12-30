// After the cpu and web builds, run node tools/qa/sim.mjs [local playtest URL].
// Each flight uses a real WebGPU player with a fresh, isolated logbook.
import assert from 'node:assert/strict'
import {execFileSync} from 'node:child_process'
import {existsSync,readFileSync,writeFileSync} from 'node:fs'
import {join,resolve} from 'node:path'
import {chromium} from 'playwright'
import {serve} from '../site/serve.mjs'
import {controls} from './scenario.mjs'
import {campaignEvents,movieSize} from './interruptions.mjs'

const build=resolve('out/sim-pad')
execFileSync('cmake',['--build','--preset','cpu','--target','capy_cpu','--parallel','1'],{stdio:'inherit'})
execFileSync('cmake',['-S','tests/replay','-B',build,'-DCMAKE_BUILD_TYPE=Release'],{stdio:'inherit'})
execFileSync('cmake',['--build',build,'--config','Release','--parallel','1'],{stdio:'inherit'})
const exe=process.platform==='win32'?'sim-pad.exe':'sim-pad'
const pilot=existsSync(join(build,exe))?join(build,exe):join(build,'Release',exe)

// Only browser inputs and the cadence of display callbacks are supplied.
// The game polls the standard Gamepad API, including its normal dead zones.
function attachController() {
  const neutral={pressed:false,touched:false,value:0}
  const pad={mapping:'standard',connected:true,index:0,id:'Practice stick',timestamp:0,
    buttons:Array(17).fill(neutral),axes:[0,0,0,0],vibrationActuator:null}
  Object.defineProperty(navigator,'getGamepads',{value:()=>[pad,null,null,null]})
  let flap=0,interval=0,stamp=0,last=-1
  const key=(value,down)=>{
    if(!value)return
    const key=value<0?'1':'2'
    document.querySelector('#view').dispatchEvent(new KeyboardEvent(down?'keydown':'keyup',
      {code:'Digit'+key,key,bubbles:true,cancelable:true}))
  }
  const schedule=window.requestAnimationFrame.bind(window)
  window.requestAnimationFrame=callback=>schedule(now=>{
    // All callbacks in one refresh receive the same timestamp.
    if(now!==last){
      stamp=interval?stamp+interval:now
      last=now
    }
    callback(stamp)
  })
  window.practiceStick={
    pace(ticks,hz){interval=ticks*1000/hz},
    move([x,y,power,guns,missile,lock,gear,brakes,change]=[0,0,0,0,0,0,0,0,0]) {
      pad.timestamp=performance.now()
      pad.axes=[x,y,0,0]
      // Standard south, east, north, left and right trigger, D-pad left and right.
      const values={0:guns,1:missile,3:lock,6:Math.max(0,-power),7:Math.max(0,power),14:gear,15:brakes}
      pad.buttons=pad.buttons.map((_,i)=>values[i]?{pressed:values[i]>.5,value:values[i],touched:true}:neutral)
      if(change!==flap){
        key(flap,false)
        key(change,true)
        flap=change
      }
    }
  }
}

async function play({inputs,ticksPerSample,hz}) {
  const observe=async()=>{
    if(game.state==='failed')throw Error(game.error)
    return (await game.snapshot()).game
  }
  const trace=[]
  const deadline=performance.now()+10*60*1000
  let s=await observe()
  practiceStick.pace(ticksPerSample,hz)
  while(s.mode==='briefing'||!s.viewReady) {
    if(performance.now()>deadline)throw Error('The briefing did not finish')
    s=await observe()
  }
  if(s.mode!=='sim'||!s.grounded||!s.campaign)throw Error('Expected a Sim campaign on the runway')
  for(const row of inputs) {
    if(performance.now()>deadline)throw Error('The campaign stopped advancing')
    const before=s.ticks
    practiceStick.move(row)
    do {
      s=await observe()
      if(performance.now()>deadline)throw Error('No input accepted at tick '+before)
    } while(!s.result&&s.ticks===before)
    trace.push({tick:s.ticks,at:s.position,actions:s.actions,beat:s.beat,advice:s.advice,
      gear:s.gear,gearTarget:s.gearTarget,flaps:s.flaps,flapTarget:s.flapTarget,
      grounded:s.grounded,landed:s.landed,returning:s.returning,
      hits:s.hits,pops:s.pops,guesses:s.guesses,misses:s.misses})
    if(s.result)break
    if(s.ticks!==before+ticksPerSample)throw Error('Input cadence changed at tick '+before)
  }
  practiceStick.move()
  return {flight:s,trace}
}

const takeoff=(power,up)=>power+' for power. Raise the nose with '+up+' at 156 kt / 80 m/s.'

// Skip while the gulp is live. The next order and a single engine idle
// should be audible on the runway after the briefing fades have finished.
async function interruptGulp(page,{state,shot}) {
  const {gulp_s:gulp,pencil_s:pencil}=JSON.parse(readFileSync('data/cinema.json')).briefing
  const {skip_hold_s:hold}=JSON.parse(readFileSync('data/play.json')).simulation
  const {fade_s:fade}=JSON.parse(readFileSync('data/mix.json')).flight
  const end=Date.now()+60000
  const observe=()=>{
    assert.ok(Date.now()<end,'Briefing or audio clock did not advance')
    return state()
  }
  let s=await observe()
  while(s.mode==='briefing'&&s.sceneSeconds<(gulp+pencil)/2-hold)s=await observe()
  assert.equal(s.mode,'briefing')
  let last=0,started=false
  await page.keyboard.down('q')
  try {
    while(s.mode==='briefing') {
      last=s.sceneSeconds
      started||=s.sound.voices.some(v=>v.sound==='fx/fx_vitamins_gulp_01')
      s=await observe()
    }
  } finally {await page.keyboard.up('q')}
  assert.ok(started&&last>=gulp&&last<pencil,'Missed the gulp window at '+last)
  const settled=s.sound.time+2*fade
  while(s.sound.time<settled)s=await observe()
  const takeoff=await shot('interrupted')
  assert.equal(takeoff.mode,'sim')
  const voices=takeoff.sound.voices.map(v=>v.sound)
  assert.ok(!voices.some(n=>/vitamins_|pencil|m01_brief/.test(n)),'Briefing cue carried onto runway')
  assert.equal(voices.filter(n=>n.endsWith('loop_tangent_idle')).length,1)
  assert.ok(voices.some(n=>n.includes('m01_takeoff')))
  console.log('Interrupted at',last,'s, runway mix at',takeoff.sound.time,'s')
}

async function keyboardTips({state,key,hold,select,shot}) {
  const end=Date.now()+120000
  let s=await state()
  while(s.mode==='briefing'||!s.viewReady) {
    assert.ok(Date.now()<end,'Did not reach the runway')
    s=await state()
  }
  assert.ok(s.mode==='sim'&&s.grounded&&s.campaign)
  assert.equal(s.advice,takeoff('Left Shift','S'))
  const pitchHistory=async(down,up)=>{
    // Read the rendered action history. Exercise both signs on each
    // setting so a previous entry cannot satisfy the next assertion.
    for(const [button,sign] of [[down,'-'],[up,'+']]) {
      await hold(button,12)
      const footer=(await state()).actions
      assert.ok(footer.split(/\s{2,}/).includes('pitch '+sign),
        button+' should show pitch '+sign+', saw '+footer)
    }
  }
  await pitchHistory('w','s')
  const edit=async()=>{
    await key('Escape')
    await select('Options')
    await select('Controls')
  }
  const resume=async()=>{
    await key('Escape') // Options
    await key('Escape') // Pause
    await key('Escape') // Runway
  }
  await edit()
  await select('Invert pitch')
  await resume()
  assert.equal((await state()).advice,takeoff('Left Shift','W'))
  await pitchHistory('s','w')

  await edit()
  await select('Edit bindings')
  // Rebind by the effect the menu promises with pitch inverted.
  await select('Nose up')
  assert.equal((await shot('inverted-waiting')).selected,'Nose up')
  await key('j')
  await select('Nose down')
  await key('u')
  assert.equal((await shot('inverted-bindings')).selected,'Nose down')
  await select('Power up')
  await key('k')
  await key('Escape') // Controls
  await resume()
  await key('k')
  const tip=await shot('remapped')
  assert.ok(tip.grounded&&tip.throttle>s.throttle,'Rebound power key did not move the throttle')
  assert.equal(tip.advice,takeoff('K','J'))
  await pitchHistory('u','j')

  // Reversing the axis again must exchange the two remapped directions.
  await edit()
  await select('Invert pitch')
  await resume()
  assert.equal((await state()).advice,takeoff('K','U'))
  await pitchHistory('j','u')
  await edit()
  await select('Restore bindings')
  await resume()
  assert.equal((await state()).advice,takeoff('Left Shift','S'))
  await pitchHistory('w','s')
}

function checkPrompts(trace,win) {
  // RaySynapse waits briefly before switching devices. Check the takeoff roll
  // as a whole, without adding any extra snapshots to the recorded flight.
  assert.ok(trace.some(f=>f.grounded&&!f.landed&&f.advice===takeoff('Right trigger','stick back')),
    'The takeoff tip did not switch to the practice stick')
  const confirmed=f=>f.advice?.includes('Gear and flaps down')
  for(const f of trace.filter(confirmed)) {
    assert.deepEqual([f.gearTarget,f.flapTarget,f.gear,f.flaps],[1,1,1,1],
      'Premature landing confirmation at tick '+f.tick)
  }
  if(!win)return
  const approach=trace.filter(f=>f.returning&&!f.grounded&&!f.landed)
  assert.ok(approach.some(f=>f.gearTarget===0&&f.advice==='Press D-pad left to lower the gear.'),
    'No gamepad gear prompt on final')
  assert.ok(approach.some(f=>f.gear>0&&f.flaps>0&&(f.gear!==f.gearTarget||f.flaps!==f.flapTarget)&&
    f.advice==='Gear or flaps moving. Hold steady.'),'No partial extension warning on final')
  assert.ok(approach.some(confirmed),'No full extension confirmation before touchdown')
  assert.ok(trace.some(f=>f.landed&&f.grounded&&f.advice==='Wheels down. Hold D-pad right and Left trigger to stop.'),
    'No gamepad braking prompt after touchdown')
}

async function freeFlightTips({state,key,select,shot}) {
  await select('Free Flight')
  await select('Flight model') // Sim keeps the new lever position after keyup.
  await select('Air start')
  for(const [idle,binding] of [['X'],['J','Alternate power down'],['I','Power down']]) {
    if(binding) {
      await key('Escape')
      await select('Options')
      await select('Controls')
      await select('Edit bindings')
      await select(binding)
      await key(idle.toLowerCase())
      for(let i=0;i<3;i++)await key('Escape')
      // Restart from the same power setting with a fresh flight tip.
      await select('Restart flight')
    }
    const end=Date.now()+120000
    let s=await state()
    while(!s.viewReady) {
      assert.ok(Date.now()<end,'Free Flight did not start')
      s=await state()
    }
    assert.ok(s.mode==='sim'&&!s.campaign&&!s.grounded&&s.gear===0)
    assert.equal(s.advice?.trim().replace(/\s+/g,' '),'S Climb Left Shift Power '+idle+' Slow down Z Camera')
    await key(idle.toLowerCase())
    const after=await shot('slow-'+idle)
    assert.ok(after.throttle<s.throttle,idle+' did not reduce power')
  }
}

// Refuse only this disposable profile's pilot storage. Settings, assets,
// the campaign and the input stream use their ordinary paths.
const noticeMs=1000*JSON.parse(readFileSync('data/play.json','utf8')).simulation.notice_s
function disabledStorage() {
  const open=IDBFactory.prototype.open
  IDBFactory.prototype.open=function(name,...args) {
    if(String(name).startsWith('raysynapse/'))throw new DOMException('Storage unavailable','SecurityError')
    return open.call(this,name,...args)
  }
}

async function checkWriteRecovery(page,{key,select,state,shot,ready}) {
  // Make an explicit save fail, then allow the next save on the same slot.
  await page.evaluate(()=>{
    const normal=IDBDatabase.prototype.transaction
    IDBDatabase.prototype.transaction=function(stores,mode,...args) {
      if(this.name.startsWith('raysynapse/')&&mode==='readwrite')
        throw new DOMException('Insufficient space','QuotaExceededError')
      return normal.call(this,stores,mode,...args)
    }
    window.restoreQuota=()=>{IDBDatabase.prototype.transaction=normal}
  })
  const save=async failed=>{
    await select('Save position')
    const end=Date.now()+10000
    while(Boolean((await state()).saveWarning)!==failed)assert.ok(Date.now()<end,'Save status did not change')
    await key('Escape')
  }
  await key('Escape')
  await save(true)
  await page.waitForTimeout(noticeMs+500)
  assert.equal((await shot('full-disk')).saveWarning,'Save failed. Progress at risk')
  await page.evaluate(()=>restoreQuota())
  await save(false)
  assert.equal((await shot('retry-save')).saveWarning,'')
  await page.reload()
  await ready()
  const end=Date.now()+20000
  while(!(await state()).logbook)assert.ok(Date.now()<end,'Retry did not reopen')
  assert.equal((await state()).bookmark,true)
}

async function rehearse(browser,url,which) {
  const folder=resolve(process.env.EVIDENCE_DIR??'builds/qa/sim',which)
  const tape=which==='win'||which==='loss'?JSON.parse(execFileSync(pilot,[which],{encoding:'utf8'})):null
  const page=await browser.newPage({viewport:{width:640,height:360}})
  const {errors,skipMovie}=campaignEvents(page,movieSize(),url)
  try {
    const ui=controls(page,folder)
    const {ready,state,select,shot}=ui
    if(tape) {
      writeFileSync(join(folder,'pad.json'),JSON.stringify(tape))
      await page.addInitScript(attachController)
    }
    if(which==='loss')await page.addInitScript(disabledStorage)
    await page.goto(url)
    await ready()
    const end=Date.now()+120000
    while(!(await state()).logbook)assert.ok(Date.now()<end,'Logbook did not open')
    assert.equal((await state()).savedCampaign,false)
    const warning=which==='loss'?'Progress lasts until exit':''
    if(warning) {
      await page.waitForTimeout(noticeMs+500)
      assert.equal((await shot('session-only')).saveWarning,warning)
    }
    if(which==='free') {
      await freeFlightTips(ui)
      await checkWriteRecovery(page,ui)
      assert.deepEqual(errors,[])
      return
    }
    if(which==='keyboard') {
      await select('Flight Manual')
      const manual=await shot('keyboard-defaults')
      assert.deepEqual([manual.page,manual.selected],['help','View or edit bindings'])
      await ui.key('Escape')
    }
    await select('Campaign')
    assert.equal((await shot('campaign')).saveWarning,warning)
    await select('Flight model')
    await select('New Campaign')
    if((await state()).mode==='opening')await skipMovie('Sim '+which+' skip',async()=>{
      await page.keyboard.down('q')
      try {
        while((await state()).mode==='opening')assert.ok(Date.now()<end,'Opening skip did not finish')
      } finally {await page.keyboard.up('q')}
    })
    if(!tape) {
      if(process.env.SKIP_DURING_GULP==='1')await interruptGulp(page,ui)
      await keyboardTips(ui)
      assert.deepEqual(errors,[])
      return
    }
    const {flight:s,trace}=await page.evaluate(play,tape)
    writeFileSync(join(folder,'flight.json'),JSON.stringify(trace))
    // On a win the debrief page exists behind the best-pass replay.
    // Wait for the visible choices, including a released stick.
    const deadline=Date.now()+60000
    for(;;) {
      const current=await state()
      if(current.mode==='paused'&&current.page==='debrief'&&current.selected)break
      assert.ok(Date.now()<deadline,'Debrief did not appear after the flight')
    }
    const endState=await shot('finish')
    console.log(which,s.ticks,'ticks',s.hits,'hits',s.pops,'pops',s.medals,'medal mask',s.commit)
    assert.deepEqual(errors,[])
    assert.equal(endState.page,'debrief')
    assert.equal(endState.saveWarning,warning)
    assert.equal(s.result,which==='win'?1:2)
    assert.equal(s.medals,which==='win'?3:0)
    checkPrompts(trace,which==='win')
    if(which==='win') {
      assert.equal(s.pops,3)
      assert.ok(s.grounded&&s.landed)
      assert.ok(trace.some(f=>f.gear===0),'The gear was never raised')
    }
    assert.ok(trace.length&&trace.every(f=>f.guesses===0&&f.misses===0),'Unexpected camera cut or missing terrain')
  } finally {await page.close()}
}

const remote=process.argv[2]
const local=remote?null:await serve()
const url=new URL(remote??local.url)
url.search=new URLSearchParams({quality:'low',locale:'en-US'})
const args=process.env.NO_AUDIO_DEVICE==='1'?['--disable-audio-output']:[]
const browser=await chromium.launch({headless:true,channel:'chromium',args})
try {
  for(const which of ['loss','win','keyboard','free'])await rehearse(browser,url.href,which)
} finally {
  await browser.close()
  local?.server.close()
}
