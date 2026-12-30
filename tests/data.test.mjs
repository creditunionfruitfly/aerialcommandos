import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'
import { test } from 'node:test'

const data = file => JSON.parse(readFileSync(file, 'utf8'))
const { actions } = data('data/input.json')
const campaign = data('data/campaign.json')
const gags = data('data/gags.json')
const world = data('data/pois.json')

test('The wrist pose is calibrated to the exported briefing camera', () => {
  const { briefing_eye } = data('data/art/gesture.json')
  const { shots } = data('data/art/previs.json').briefing
  const { keys } = shots.find(shot => shot.name === 'B02_Call')
  assert.ok(keys.length)
  for (const key of keys) assert.deepEqual(key.slice(1, 4), briefing_eye)
})

test('Formation and sonar markers fit the renderer’s vertex color range', () => {
  const { course } = data('data/art/sortie.json')
  for (const name of ['ink', 'white', 'amber', 'aqua', 'sonar', 'echo_tip', 'echo_edge']) {
    assert.equal(course[name].length, 3, 'course.' + name)
    for (const channel of course[name])
      assert.ok(Number.isFinite(channel) && channel >= 0 && channel <= 1, 'course.' + name + ' outside linear RGB')
  }
  for (const opacity of [course.alpha, course.trail_alpha])
    assert.ok(Number.isFinite(opacity) && opacity >= 0 && opacity <= 1, 'Invalid marker opacity')
})

function index(rows) {
  const byId = new Map(rows.map(row => [row.id, row]))
  assert.equal(byId.size, rows.length, 'Duplicate IDs')
  return byId
}

test('input IDs, keys and pads match actions.hpp in both directions', () => {
  const source = readFileSync('actions.hpp', 'utf8').replace(/\/\/[^\n]*/g, '')
  const ids = source.match(/enum class Do\s*\{([^}]+)\}/s)[1].match(/\w+/g)
  const entries = [...source.matchAll(/\{Do::(\w+),\s*"([^"]+)",\s*Type::(\w+),\s*\{([^}]+)\}\}/g)]
  assert.deepEqual(ids, [...index(actions).keys()])
  assert.deepEqual(entries.map(m => m[1]), ids)
  assert.deepEqual(entries.map(m => m[2]), ids)
  const keyName = code => ({ ControlLeft: 'leftControl', ShiftLeft: 'leftShift' })[code] ??
    code.replace(/^Key/, '').replace(/^./, c => c.toLowerCase())
  for (const [i, { id, keys, kind, pad }] of actions.entries()) {
    const [, , , type, bindings] = entries[i]
    const paired = kind === 'axis' || kind === 'step'
    if (id === 'pitch' || id === 'roll') {
      assert.equal(type, 'stick')
      assert.match(bindings, /\bwasd\b/)
      assert.deepEqual(keys, id === 'pitch' ? { '-': 'KeyW', '+': 'KeyS' } : { '-': 'KeyA', '+': 'KeyD' })
      assert.equal(pad, id === 'pitch' ? 'leftStick.y' : 'leftStick.x')
    } else {
      assert.equal(type, paired ? 'axis' : 'button', id)
      const expected = paired ? [keys['-']].flat().flatMap(k => [k, keys['+']]) : keys
      assert.deepEqual([...bindings.matchAll(/Key::(\w+)/g)].map(m => m[1]), expected.map(keyName), id)
    }
    const pads = pad === 'rightStick'
      ? ['rightStickUp', 'rightStickDown', 'rightStickLeft', 'rightStickRight']
      : [pad].flat().filter(Boolean).map(name => name.split('.')[0])
    assert.deepEqual([...bindings.matchAll(/Pad::(\w+)/g)].map(m => m[1]), pads, id)
  }
})

test('mission theaters and points belong to the supplied map', () => {
  const theaters = index(world.theaters)
  const points = index(world.pois)
  for (const mission of campaign.missions) {
    const place = theaters.get(mission.theater)
    assert.ok(place, mission.id + ' has unknown theater ' + mission.theater)
    for (const id of mission.pois) {
      assert.ok(points.has(id), mission.id + ' has unknown point ' + id)
      assert.equal(points.get(id).theater, place.id, id)
      assert.ok(place.pois.includes(id), id + ' is missing in ' + place.id)
    }
  }
})

test('interludes and every named gag mission reference the campaign', () => {
  const missions = index(campaign.missions)
  const known = name => assert.ok(missions.has(name), 'Unknown mission ' + name)
  known(campaign.hero.call_sign_given_in)
  for (const cut of campaign.interludes) {
    known(cut.after)
    known(cut.before)
    assert.equal(missions.get(cut.after).number + 1, missions.get(cut.before).number, cut.id)
  }
  function checkGags(value) {
    if (value === null || typeof value !== 'object') return
    for (const [key, child] of Object.entries(value)) {
      if (key === 'missions') child.forEach(known)
      else if (key === 'mission') known(child)
      else checkGags(child)
    }
  }
  checkGags(gags)
})

test('Approach radio IDs point to recorded, captioned calls in the correct theater',()=>{
  const edit=data('data/audio/act.json')
  const text=data('data/strings.json')
  const registered=new Set()
  for(const name of edit.missions) {
    const m=data('data/missions/'+name+'.json')
    for(const id of Object.values(m.outbound?.radio??{})) {
      assert.ok(!registered.has(id),'Duplicate approach call '+id)
      registered.add(id)
      const line=text[id]
      assert.ok(line?.caption?.trim()&&line.file&&line.duration_s>0&&line.duration_s<3,id)
      assert.equal(line.speaker.toLowerCase(),edit.voice[id][0].split('_')[0],id)
      assert.equal(line.theater,edit.departure_radio.includes(id)?undefined:m.theater,id)
    }
  }
  for(const id of edit.departure_radio)assert.ok(registered.has(id),id)
})

test('the Loofah shot script flies for exactly twenty seconds', () => {
  const { fps, steps } = data('tests/flights/loofah.json')
  assert.equal(fps, data('data/flight/easy.json').tick_hz)
  let frames = 0
  for (const step of steps) {
    if (step.shot) frames = Math.max(frames, 1)
    else if (step.frames) frames += step.frames
    else if (step.press) frames += 1
    else frames += (step.seconds ?? step.wait) * fps
  }
  assert.equal(frames, fps * 20)
})
