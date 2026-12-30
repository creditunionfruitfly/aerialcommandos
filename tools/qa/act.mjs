// Exercise the shipped campaign with an isolated logbook. The pilot has
// ordinary keyboard input and the same radio and instrument cues as the player.
import {strict as assert} from 'node:assert'
import {mkdtempSync,readFileSync,writeFileSync,rmSync} from 'node:fs'
import {join,resolve} from 'node:path'
import {tmpdir} from 'node:os'
import {chromium,_electron} from 'playwright'
import {campaignEvents,movieSize} from './interruptions.mjs'
import {controls,testWindow} from './scenario.mjs'
import {serve} from '../site/serve.mjs'
import {checkRadioResume} from './resume.mjs'
import {checkVoices} from './listen.mjs'

const json=file=>JSON.parse(readFileSync(file))
const rate=json('data/flight/easy.json').tick_hz
const recordSound=process.env.RECORD_ACT==='1'
const alternate=process.env.ALT_ROUTE==='1'
const early=process.env.EARLY_BANK
if(early)assert.ok(['left','right'].includes(early),'EARLY_BANK must be left or right')
const drift=early?{...json('data/measurement.json').early_bank,input:early==='left'?'a':'d'}:null
const swan=json('data/missions/swan-song.json').flight
const resume=process.env.CHECK_RESUME==='1'
  ?json('data/strings.json')[json('data/flags.json').defaults.swan_route?'m02.tail':'m02.pair']
  :null
const choice=process.argv[2]
const installed=choice&&!choice.startsWith('http')
const title='Capy Aerial Commandos'
const folder=resolve(process.env.EVIDENCE_DIR??'builds/qa/act')
const profile=mkdtempSync(join(tmpdir(),'commando-act-'))
const ticks=Math.round(json('data/flight/act-one.json').guidance.target_time_s*rate)
const toDisk=(name,value)=>writeFileSync(join(folder,name+'.json'),JSON.stringify(value,null,2))

// Opt-in evidence from this game's mixer, before output muting. No
// microphone permission, desktop audio access or system settings changes.
function observeMixer() {
  const connect=AudioWorkletNode.prototype.connect
  let node
  AudioWorkletNode.prototype.connect=function(to,...args) {
    const result=connect.call(this,to,...args)
    if(to===this.context.destination)node=this
    return result
  }
  let stop
  window.takeSound=()=>{
    if(!node)throw Error('No RaySynapse mixer')
    const tap=node.context.createMediaStreamDestination()
    connect.call(node,tap)
    const recorder=new MediaRecorder(tap.stream,{mimeType:'audio/webm;codecs=opus',audioBitsPerSecond:192000})
    const pieces=[]
    recorder.ondataavailable=event=>pieces.push(event.data)
    const finish=new Promise((yes,no)=>{
      recorder.onstop=yes
      recorder.onerror=e=>no(e.error)
    })
    recorder.start(5000)
    stop=async()=>{
      recorder.stop()
      await finish
      node.disconnect(tap)
      for(const track of tap.stream.getTracks())track.stop()
      if(!pieces.length)throw Error('Empty game recording')
      const reader=new FileReader()
      const data=new Promise((yes,no)=>{
        reader.onload=()=>yes(reader.result.split(',')[1])
        reader.onerror=()=>no(reader.error)
      })
      reader.readAsDataURL(new Blob(pieces))
      return data
    }
  }
  window.endSound=()=>stop()
}

// Run next to the display callbacks, so input never waits for a round trip
// to the test process. Never set a score, pilot position or checkpoint.
async function flyChapter({mission,rate,ticks,checkpoint,alternate,maxSeconds,missTanker,drift}) {
  // Follow the same on-screen instructions that a pilot sees, using
  // the factory bindings and the reaction time in data/flight/act-one.json.
  function controlFor(s) {
    if(missTanker&&!s.routeGuide&&s.beat===1) {
      // Reproduce a pilot who misses the blimp, then obey only the HUD.
      divertedAt??=s.ticks
      const elapsed=(s.ticks-divertedAt)/rate
      if(elapsed<missTanker.left_s)return 'a'
      if(elapsed<missTanker.left_s+missTanker.level_s)return ''
    }
    const advice=s.advice??''
    if(s.mission===1) {
      if(advice.endsWith('for take-off power.'))return 'shift'
      if(advice.startsWith('Keep power on.'))return 'shift s'
      if(advice.startsWith('Hold D '))return 'd'
      if(advice.startsWith('Hold A '))return 'a'
      if(advice.endsWith('to fire carrots.'))return 'space'
      if(advice.startsWith('Locked. Tap '))return 'v'
      if(advice.endsWith('for the other duck.'))return 't'
    }
    if(advice.includes('Drop flares now'))return 'f'
    const cue=s.guidePrompt??''
    if(s.routeGuide) {
      if(s.routeChoice&&alternate&&s.highRoute)return 't'
      if(cue==='BANK RIGHT')return 'd'
      if(cue==='BANK LEFT')return 'a'
      if(cue==='CLIMB')return 's'
      if(cue==='DESCEND')return 'w'
      if(cue==='USE GUNS')return 'space'
      if(cue==='FLARES')return 'f'
    } else if(s.mission===2||s.mission===5) {
      // The small corrections in a chase must also be visible orders.
      // Only the audit trail below records numerical target bearings.
      if(cue==='TURN RIGHT')return 'd'
      if(cue==='TURN LEFT')return 'a'
      if(cue.endsWith('LAUNCH'))return 'v'
      if(cue.endsWith('GUNS'))return 'space'
    }
    if(advice.startsWith('Descend with'))return 'w'
    if(advice.startsWith('Climb with'))return 's'
    if(s.guidePrompt?.endsWith('LAUNCH'))return 'v'
    if(s.guidePrompt?.endsWith('SWITCH'))return 't'
    if(s.guidePrompt?.endsWith('DROP'))return 'g'
    return ''
  }
  const log=[],photos=[],held=new Set(),heard=new Set(),music=new Set(),words=new Set()
  const start=performance.now()
  const capture=(name,s)=>{
    const canvas=document.querySelector('#view')
    const image=document.createElement('canvas')
    image.width=Math.min(1152,canvas.width)
    image.height=Math.round(image.width*canvas.height/canvas.width)
    image.getContext('2d').drawImage(canvas,0,0,image.width,image.height)
    photos.push({name,image,at:s.ticks,time:s.sceneSeconds})
  }
  function change(key,down) {
    if(held.has(key)===down)return
    if(down)held.add(key)
    else held.delete(key)
    const code=key==='shift'?'ShiftLeft':key==='space'?'Space':'Key'+key.toUpperCase()
    const text=key==='shift'?'Shift':key==='space'?' ':key
    document.querySelector('#view').dispatchEvent(new KeyboardEvent(down?'keydown':'keyup',
      {code,key:text,shiftKey:held.has('shift'),bubbles:true,cancelable:true}))
  }
  const set=keys=>{
    for(const key of held)if(!keys.includes(key))change(key,false)
    for(const key of keys)change(key,true)
  }
  let signature='',choice='',since=0,lastBeat=-1
  let first,firstBoss,stop,divertedAt,skips=0,lastLeg='',nextReport=0
  let release=0,command='',pressed=false
  const cues=[]
  let limited=0,mixPeak=0
  const fills=new Map()
  const has=name=>photos.some(p=>p.name===name)
  for(;;) {
    if(game.state==='failed')throw Error(game.error)
    const s=(await game.snapshot()).game
    if(performance.now()-start>maxSeconds*1000)throw Error('Time limit '+mission+' at '+s.page+' '+s.ticks)
    if(s.mission!==mission)throw Error('Unexpected mission '+s.mission+', '+s.mode+' in '+mission)
    const leg=s.outbound+'-'+s.station
    const mark=[s.mode,s.scene,s.beat,s.result,s.hits,s.gate,s.caption,s.actions,
      s.guidePrompt?.split(' ')[0],leg,s.highRoute].join('|')
    const observation={tick:s.ticks,mark,alt:s.position[1],advice:s.advice,
      bearing:s.targetBearingOffset_deg,missiles:s.missiles}
    if(mark!==signature){log.push(observation);signature=mark}
    for(const v of s.sound.voices)if(v.heard)heard.add(v.sound)
    if(s.caption)words.add(s.caption)
    if(s.sound.music)music.add(s.sound.music)
    const audio=s.sound
    if(audio.failed||s.guesses||s.misses||s.fleetFailed||s.regionalSoundFailures)
      throw Error('Runtime fault at '+s.ticks+' '+JSON.stringify([audio.problems,s.lastMiss,s.guesses,s.fleetFailed,s.regionalSoundFailures]))
    skips=Math.max(skips,audio.skipped)
    limited=Math.min(limited,audio.limitedDb)
    mixPeak=Math.max(mixPeak,audio.peak)
    if(s.page==='debrief'&&s.mode==='paused'&&s.selected){stop=s;break}
    if(s.mode==='briefing') {
      if(s.sceneSeconds>5.5&&!has('briefing'))capture('briefing',s)
      continue
    }
    if(s.mode==='boss') {
      if(!firstBoss)firstBoss=s
      if(s.ticks!==firstBoss.ticks)throw Error('Flight clock advanced inside the reveal')
      if(s.scene==='Big Peel'&&s.sceneSeconds>3.7&&!has('surface'))capture('surface',s)
      if(s.wholeBottle&&s.sceneSeconds>2.45&&!has('cheeks'))capture('cheeks',s)
    }
    if(s.mode!=='easy'||s.result||!s.viewReady) {
      set([])

      if(s.mode==='replay'&&s.sceneSeconds>1.6&&!has('pass'))capture('pass',s)
      continue
    }
    if(checkpoint&&s.caption?.includes(checkpoint)) {
      set([])
      return {point:s}
    }
    first??=s
    if(lastLeg!==leg||s.ticks>=nextReport) {
      const course={mission,tick:s.ticks,leg,high:s.highRoute,beat:s.beat,prompt:s.guidePrompt,advice:s.advice,
        position:s.position.map(Math.round),heading:s.heading_rad*180/Math.PI,controls:[...held]}
      console.info('Pilot '+JSON.stringify(course))
      lastLeg=leg
      nextReport=s.ticks+rate*30
    }
    if(s.routeGuide&&s.rearm>0&&s.rearm<1) {
      // The optional tanker at the inlet can be in range while the
      // pilot is still following a marker. Check turns only on a leg
      // with an actual rearming order, including its first few frames.
      const fill=fills.get(leg)??{}
      if(/^(BANK |HOLD BANK)/.test(s.guidePrompt))fill.bank??=s.ticks
      if(s.guidePrompt==='REARMING') {
        // The late countdown alone can miss the ship passing through
        // the view. Review entry, the midpoint and the departing jet.
        fill.ordered=true
        if(!has('refill-entry'))capture('refill-entry',s)
        if(s.rearm>=.5&&!has('refill-middle'))capture('refill-middle',s)
        if(s.rearm>=.8&&!has('refill'))capture('refill',s)
      }
      if(fill.ordered&&fill.bank)throw Error('Bank order during refill at '+fill.bank)
      fills.set(leg,fill)
    }
    if(mission===2&&!s.routeGuide&&s.guidePrompt?.endsWith('SWITCH')&&!has('pair'))capture('pair',s)
    if(s.routeGuide&&!has('approach-'+s.outbound))capture('approach-'+s.outbound,s)
    if(mission===5&&s.routeGuide&&s.sound.music==='music/mus_banana_fight'&&!has('scouts'))capture('scouts',s)
    if(mission===5&&!s.routeGuide&&s.guidePrompt?.startsWith('REARM')) {
      if(!has('hose'))capture('hose',s)
      if(s.rearm>=.5&&!has('hose-middle'))capture('hose-middle',s)
    }
    if(s.duckHint&&!has('duck'))capture('duck',s)
    if(s.routeChoice&&!has('fork-'+s.highRoute))capture('fork-'+s.highRoute,s)
    if(s.beat!==lastBeat) {
      capture('beat-'+s.beat,s)
      lastBeat=s.beat
    }
    const next=controlFor(s)
    if(next!==choice){choice=next;since=s.ticks;pressed=false}
    if(s.ticks>=release)command=''
    if(s.ticks-since>=ticks&&!pressed) {
      pressed=true
      command=choice
      release=['v','t','g','f'].includes(choice)?s.ticks+Math.round(rate/12):Infinity
      cues.push({input:choice,after:s.ticks-since,...observation})
      if(choice&&!has('first-action'))capture('first-action',s)
      if(drift&&s.advice?.endsWith('to center the marked duck.')&&!has('correct'))capture('correct',s)
      if(mission===1&&choice==='space'&&!has('shoot'))capture('shoot',s)
      if(mission===1&&choice==='d'&&!has('turn'))capture('turn',s)
    }
    if(drift&&s.ticks>=drift.tick&&s.ticks<drift.tick+Math.round(drift.seconds*rate))set([drift.input])
    else set(command?command.split(' '):[])
  }
  set([])

  return {first,firstBoss,stop,log,cues,skips,limited,mixPeak,heard:[...heard],music:[...music],words:[...words],
    refills:photos.filter(p=>p.name.startsWith('refill')).map(({name,at})=>({name,at})),
    elapsed:Math.round((performance.now()-start)/1000),
    photos:photos.map(({image,...meta})=>({...meta,png:image.toDataURL('image/png').split(',')[1]}))}
}

async function play(page,url) {
  const {errors,skipMovie}=campaignEvents(page,movieSize(),url)
  const input=controls(page,folder)
  const {ready,state,key,select,shot,frames}=input
  const requests=[]
  page.on('request',req=>{
    const file=new URL(req.url()).pathname.split('/').at(-1)
    if(/^(?:audio-|swan\.pack|guide\.pack|big_peel\.pack)/.test(file))requests.push(file)
  })
  if(recordSound)await page.addInitScript(observeMixer)
  // Electron starts its first navigation before Playwright attaches.
  // Finish that load before measuring a complete document with the
  // network probes and, if requested, an audio tap installed from boot.
  if(installed) {
    await ready()
    await page.reload()
  } else await page.goto(url)
  await ready()
  const wait=async(test,why)=>{
    const until=Date.now()+180000
    while(Date.now()<until) {
      const s=await state()
      if(test(s))return s
      if(s.mode==='briefing'&&why.startsWith('Movie'))throw Error(why)
    }
    throw Error(why)
  }
  try {
    page.on('console',m=>{
      if(m.type()==='error'||m.text().startsWith('Pilot '))console.log(m.text().slice(0,500))
    })
    const front=await wait(s=>s.logbook&&s.page==='title','Missing fresh profile')
    assert.equal(front.savedCampaign,false)
    assert.deepEqual(requests,[],'A regional asset was in the title download')
    console.log('New profile',front.commit)
    if(process.env.EXPECT_COMMIT)assert.equal(front.commit,process.env.EXPECT_COMMIT)
    if(process.env.ACT_REFERENCE==='1') {
      // The engine's reference loudness test uses full in-game levels.
      // These belong to an isolated profile and never change system audio.
      const levels=json('data/play.json').options
      await select('Options')
      await select('Sound')
      for(const name of ['Master','Music','Effects','Speech','Menus']) {
        assert.equal((await state()).selected,name)
        const start=levels[name==='Master'?'volume':name.toLowerCase()]
        for(let i=0;i<Math.ceil((1-start)/levels.volume_step);i++)await key('ArrowRight')
        await key('ArrowDown')
      }
      await shot('reference')
      await key('Escape')
      await key('Escape')
    }
    await select('Campaign')
    assert.equal((await state()).selected,'New Campaign')
    await select('New Campaign')
    const opening=await wait(s=>s.mode!=='title','No departure')
    console.log('Film',opening.mode,opening.scene,opening.movie)
    assert.ok(opening.movie,'The player entered the briefing without the movie')
    const watching=await page.waitForFunction(()=>{
      const movie=document.getElementById('opening-film')
      if(!movie||movie.error)return 'unavailable'
      const button=document.querySelector('#film-leader button')
      if(button&&!button.hidden)return 'gesture'
      if(!movie.paused)return 'playing'
    },null,{timeout:30000})
    const startup=await watching.jsonValue()
    console.log('Movie status',startup)
    assert.notEqual(startup,'unavailable')
    if(startup==='gesture')await page.keyboard.press('Enter')
    await wait(s=>s.sceneSeconds>.5,'Movie clock not advancing')
    if(process.env.SKIP_OPENING==='1')await skipMovie('new campaign',async()=>{
      await page.keyboard.down('q')
      try {await wait(s=>s.mode!=='opening','Unresponsive skip')}
      finally {await page.keyboard.up('q')}
    })
    else await wait(s=>s.mode!=='opening','Film did not hand off')
    const audit=[]
    for(let mission=1;mission<=5;mission++) {
      if(mission>1)await select('Next mission')
      console.log('Starting',mission,new Date().toISOString())
      const id='m0'+mission
      if(recordSound)await page.evaluate(()=>window.takeSound())
      const {photos,...report}=await page.evaluate(flyChapter,{
        mission,rate,ticks,drift,checkpoint:mission===2?resume?.caption:null,
        alternate,maxSeconds:2*swan.route_limit_s
      })
      if(recordSound) {
        const webm=Buffer.from(await page.evaluate(()=>window.endSound()),'base64')
        assert.ok(webm.length>0)
        writeFileSync(join(folder,id+'-mix.webm'),webm)
      }
      if(resume&&mission===2) {
        assert.ok(report.point,'Pilot missed the first regional checkpoint')
        await checkRadioResume(page,input,report.point,resume,installed,rate)
        assert.deepEqual(errors,[])
        return
      }
      for(const {name,png} of photos)writeFileSync(join(folder,id+'-'+name+'.png'),Buffer.from(png,'base64'))
      toDisk(id,report)
      const {stop,heard,first,elapsed,skips}=report
      await shot(id+'-debrief')
      const lines=heard.filter(v=>v.includes(id+'_brief_'))
      console.log(id,stop.ticks,elapsed,stop.result,stop.reason,stop.medals,stop.savedMission,lines.length,'lines',skips,'skipped')
      console.log('Mix',stop.sound.loudness,'LUFS',report.limited,'dB limiting,',report.mixPeak,'peak')
      assert.equal(stop.result,1,id+' lost')
      checkVoices(report)
      const route=[null,null,'swan_route','tide_route','needle_route','peel_route'][mission]
      if(route&&json('data/flags.json').defaults[route]) {
        assert.ok(first.routeGuide,id+' started on the short approach')
        if(mission===5)assert.ok(photos.some(p=>p.name==='scouts'),'Missing scout battle score')
        if(mission===3)assert.ok(photos.some(p=>p.name==='duck'),'Missing channel duck signal')
        assert.ok(photos.some(p=>p.name==='fork-'+!alternate),id+' missed the requested route')
        if(mission!==4) {
          assert.deepEqual(report.refills.map(p=>p.name),['refill-entry','refill-middle','refill'],id+' incomplete refill')
          const [entry,middle,late]=report.refills
          assert.ok(entry.at<middle.at&&middle.at<late.at,id+' missing the view beside Juice Box')
        }
      }
      assert.equal(stop.medals&3,3,id+' clean medal')
      assert.equal(stop['medals0'+mission]&3,3)
      assert.equal(stop.savedMission,Math.min(5,mission+1))
      assert.equal(stop.actComplete,mission===5)
      assert.equal(stop.replayMission,false)
      assert.ok(stop.hasPass&&photos.some(p=>p.name==='pass'))
      assert.ok(first.campaign)
      if(mission===1) {
        const lines=json('data/strings.json')
        const timeOf=id=>report.log.find(event=>event.mark.includes(lines[id].caption))?.tick
        const hit=timeOf('m01.first_hit.01'),twins=timeOf('m01.parade')
        assert.ok(twins-hit>=Math.floor(lines['m01.first_hit.01'].duration_s*rate),
          'The first-hit line and caption must finish before the twins are announced')
        if(drift) {
          const nudge=report.cues.find(c=>c.advice?.endsWith('to center the marked duck.'))
          assert.ok(nudge&&nudge.tick>drift.tick&&nudge.tick<hit,'No correction before firing')
          assert.equal(nudge.input,drift.input==='a'?'d':'a','Correction banked away from the duck')
          assert.ok(photos.some(p=>p.name==='correct'))
          assert.deepEqual(errors,[])
          console.log('Recovered from the early bank to the',early,'at tick',nudge.tick)
          return
        }
      }
      if(mission!==1&&mission!==3)assert.ok(stop.fleetLoaded>0)
      assert.ok(!heard.some(v=>mission!==1&&v.includes('m01_first_hit')))
      if(mission===5) {
        assert.ok(report.firstBoss&&photos.some(p=>p.name==='cheeks'))
        assert.ok(photos.some(p=>p.name==='hose-middle'),'Flew past Juice Box after the escorts')
        assert.equal(report.firstBoss.missiles,json('data/weapons.json').missile.carried,
          'Enter the reveal with a fresh rack')
      }
      audit.push({mission,requests:[...requests],lines,skips})
    }
    toDisk('requests',audit)
    if(process.env.CHECK_RECOVERY==='1') {
      console.log('Replay Going Bananas with a missed refill',new Date().toISOString())
      await select('Replay Going Bananas')
      await wait(s=>s.mode==='briefing'&&s.mission===5,'Missing logbook replay')
      const {photos,...again}=await page.evaluate(flyChapter,{
        mission:5,rate,ticks,alternate:false,
        missTanker:json('data/measurement.json').missed_tanker,maxSeconds:2*swan.route_limit_s
      })
      toDisk('recovery',again)
      for(const {name,png} of photos)writeFileSync(join(folder,'recovery-'+name+'.png'),Buffer.from(png,'base64'))
      await shot('recovery-debrief')
      assert.ok(again.first.replayMission&&again.stop.actComplete)
      assert.ok(again.firstBoss.missiles<json('data/weapons.json').missile.carried,'Missed-refill test took on fuel')
      assert.ok(again.log.some(s=>!s.missiles&&s.mark.split('|')[8]==='REARM'),'No empty-rack recovery')
      assert.ok(photos.some(p=>p.name==='hose-middle'),'Missed the return to Juice Box')
      assert.equal(again.stop.result,1,'Could not recover from the missed refill')
      checkVoices(again)
      console.log('Recovered with',again.stop.hits,'hits at tick',again.stop.ticks)
    }
    await select('Return to title')
    await frames(30)
    await page.reload()
    await ready()
    const loaded=await wait(s=>s.logbook,'Logbook unavailable after reload')
    for(let i=1;i<=5;i++)assert.equal(loaded['medals0'+i]&3,3)
    assert.equal(loaded.actComplete,true)
    assert.equal(loaded.briefPending,false)
    await select('Campaign')
    assert.equal((await state()).selected,'Mission logbook')
    await select('Mission logbook')
    await shot('logbook')
    await select('Hangar')
    await shot('factory')
    await key('ArrowLeft')
    await key('ArrowDown')
    await key('ArrowRight')
    await frames(5)
    const painted=await shot('hangar')
    assert.equal(painted.camouflage,5)
    assert.equal(painted.noseArt,1)
    assert.equal(painted.badge,0)
    await frames(45)
    await page.reload()
    await ready()
    await wait(s=>s.logbook,'Logbook did not recover after Hangar')
    await select('Free Flight')
    await select('Air start')
    await wait(s=>s.mode==='easy'&&s.viewReady,'Painted jet did not launch')
    await frames(35)
    const flying=await shot('painted')
    assert.equal(flying.camouflage,5)
    assert.equal(flying.noseArt,1)
    assert.equal(flying.badge,0)
    assert.equal(flying.actComplete,true)
    assert.deepEqual(errors,[])
    for(const {lines} of audit)assert.equal(lines.length,4,'Every briefing should play all four voices')
    console.log('Act One complete, 10 medals persisted, all briefings heard.')
  } catch(error) {
    await shot('failure').catch(()=>{})
    console.log('Last view',await page.evaluate(()=>[game.state,game.error,window.flightFilm?.state]))
    console.log('Errors',errors)
    throw error
  }
}

// Headless Macs without a running system output device can leave the AAC
// clock stopped. An opt-in null device preserves the media and mixer clocks.
const audio=process.env.NO_AUDIO_DEVICE==='1'?['--disable-audio-output']:[]
let app,browser,local
try {
  if(installed) {
    const executablePath=resolve('builds',choice,title+'.app/Contents/MacOS',title)
    app=await _electron.launch({executablePath,args:['--user-data-dir='+profile,'--mute-audio',...audio],timeout:90000})
    await app.evaluate(({dialog})=>{dialog.showMessageBoxSync=()=>1})
    await play(await testWindow(app),'capy://game/aerialcommandos/')
  } else {
    if(!choice)local=await serve(0,process.env.PLAYER??'dist/web')
    browser=await chromium.launch({headless:true,channel:'chromium',args:audio})
    const page=await browser.newPage({viewport:{width:960,height:540}})
    await play(page,choice??local.url)
  }
} finally {
  await app?.close()
  await browser?.close()
  local?.server.close()
  rmSync(profile,{recursive:true,force:true})
}
