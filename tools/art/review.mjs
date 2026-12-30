// Read the very same bytes that will be copied to models/. No Blender install needed.
import { strict as assert } from 'node:assert'
import { createHash } from 'node:crypto'
import { reviewLivery } from './markings.mjs'
import { decode, inspectFlight, inspectInstruments } from './geometry.mjs'
import { readFileSync, writeFileSync, existsSync, mkdirSync } from 'node:fs'
import { dirname, resolve } from 'node:path'
import { fileURLToPath } from 'node:url'

const json = file => JSON.parse(readFileSync(file, 'utf8'))
const { Tangent, palette } = json('data/art/design.json')
const { pulp_wagon, zephyr_peel } = json('data/art/airframes.json')
const planes = { tangent: Tangent, pulp_wagon, zephyr_peel }
const { orange, missile } = json('data/weapons.json')
const { limits, tanker } = json('data/art/fit.json')
const head = json('data/art/head.json')
const finish = json('data/art/finish.json')
const pilotKeys = [...head.face, ...Object.keys(head.visemes).map(v => 'viseme_' + v), ...head.special]

function parse(bytes) {
  assert.equal(bytes.toString('ascii', 0, 4), 'glTF', 'Missing binary glTF. Fetch art/export/tangent.glb through Git LFS.')
  assert.equal(bytes.readUInt32LE(4), 2)
  assert.equal(bytes.readUInt32LE(8), bytes.length, 'Incomplete GLB')
  assert.equal(bytes.toString('ascii', 16, 20), 'JSON')
  const end = 20 + bytes.readUInt32LE(12)
  const gltf = JSON.parse(bytes.toString('utf8', 20, end))
  assert.equal(bytes.toString('ascii', end + 4, end + 8), 'BIN\0')
  assert.equal(end + 8 + bytes.readUInt32LE(end), bytes.length)
  const binary = bytes.subarray(end + 8)
  for (const v of gltf.bufferViews) {
    assert.equal(v.buffer, 0)
    assert.ok((v.byteOffset ?? 0) + v.byteLength <= binary.length, 'Reference outside binary data')
  }
  return { gltf, binary }
}

function mountPoints(g, expected, type) {
  const pivot = (name, x, y, z) => {
    const socket = g.nodes.find(node => node.name === name)
    assert.ok(socket && [x, z, -y].every((v, i) => Math.abs(v - socket.translation[i]) < limits.bind_m),
      type + ' incorrect pivot ' + name)
  }
  let count = 0
  function pair(x, y, z) {
    for (const side of [-1, 1]) pivot('rack_' + String(++count).padStart(2, '0'), side * x, y, z)
  }
  const fruit = []
  for (const [y, ...xs] of expected.orange_rows) {
    for (const x of xs) {
      pair(x, y, expected.orange_z)
      for (const [a, b] of fruit) assert.ok(Math.hypot(a - x, b - y) > orange.diameter_m, 'Crowded orange racks')
      fruit.push([x, y])
    }
  }
  assert.equal(count, orange.carried[type])
  for (const [x, y] of expected.missile_pairs) pair(x, y, expected.missile_z)
  assert.equal(count, orange.carried[type] + missile.carried)
  for (const [i, [x, y, z, scale]] of expected.engines.entries()) {
    pivot(i ? 'nozzle_R' : 'nozzle', x, y + expected.nozzle_pivot * scale, z)
  }
}

function mounts(type, count) {
  const stations = json('data/art/stations.json')
  const body = type.replace(/_(.)/g, (_, c) => c.toUpperCase())
  const sockets = stations.pairs[body].flatMap(([x, y, z]) => [[-x, y, z], [x, y, z]])
  assert.equal(sockets.length, count, type + ' release station count')
  return sockets.map((aim, index) => ({
    aim, size: index < orange.carried[type] ? orange.diameter_m : stations.mounted.missile_length,
    lo: [Infinity, Infinity, Infinity], hi: [-Infinity, -Infinity, -Infinity]
  }))
}

function measureStation(s, positions, view, binary, i) {
  assert.equal(positions.componentType, 5126)
  const start = (view.byteOffset ?? 0) + (positions.byteOffset ?? 0) + i * (view.byteStride ?? 12)
  for (let axis = 0; axis < 3; axis++) {
    const v = binary.readFloatLE(start + axis * 4)
    s.lo[axis] = Math.min(s.lo[axis], v)
    s.hi[axis] = Math.max(s.hi[axis], v)
  }
}

export function review(bytes, type = 'tangent') {
  const expected = planes[type]
  const stores = orange.carried[type] + missile.carried
  const { gltf: g, binary } = parse(bytes)
  for (const p of g.meshes.flatMap(m => m.primitives)) {
    const { min, max } = g.accessors[p.attributes.POSITION]
    const extent = max.map((v, i) => Math.max(v, -min[i]))
    assert.ok(Math.hypot(...extent) <= tanker.jet_radius_m, type + ' exceeds the refill clearance sphere')
  }
  assert.ok(bytes.length <= finish.limit.bytes, type + ' transfer budget')
  assert.ok(g.images.length <= finish.limit.textures, type + ' texture budget')
  if (expected.engines) mountPoints(g, expected, type)
  const vertices = inspectFlight({ gltf: g, binary })
  inspectInstruments({ gltf: g, binary }, finish.instruments)
  const joints = g.skins[0].joints.map(i => g.nodes[i].name)
  const paired = ['elevon', 'rudder', 'flap', 'eye', 'ear', 'cheek', 'upperarm', 'forearm', 'hand', 'thigh', 'shin', 'foot']
  const names = ['root', 'gear', 'gear_doors', 'nozzle', 'airbrake', 'belt', 'canopy', 'stick', 'pedals',
    'throttle', 'needle_height', 'needle_speed', 'needle_rpm', 'needle_heading', 'head', 'jaw',
    'bottle', 'cap', 'fill', ...paired.flatMap(name => [name + '_L', name + '_R'])]
  if (expected.engines?.length === 2) names.push('nozzle_R')
  const racks = Array.from({ length: Math.max(stores, 24) }, (_, i) => 'rack_' + String(i + 1).padStart(2, '0'))
  for (const key of [...names, ...racks]) assert.ok(joints.includes(key), 'Missing control ' + key)
  assert.ok(g.animations.some(a => a.name === 'idle' && a.channels.length))
  const node = g.nodes.find(n => n.name === 'Tangent.Face')
  assert.equal(node.skin, 0)
  const face = g.meshes[node.mesh]
  assert.deepEqual(new Set(face.extras.targetNames), new Set(pilotKeys))
  assert.ok(face.weights.every(n => n === 0), 'The face must be neutral in the bind pose')
  for (const name of ['PilotIris', 'Glint']) {
    assert.ok(face.primitives.some(p => g.materials[p.material].name === name), type + ' missing ' + name)
  }
  face.extras.targetNames.forEach((key, i) => {
    const deltas = face.primitives.map(p => g.accessors[p.targets[i].POSITION])
    assert.ok(deltas.some(a => a.max.some((v, j) => v !== 0 || a.min[j] !== 0)), 'Empty shape ' + key)
  })

  const alpha = g.materials.find(m => m.name === 'Canopy')
  assert.equal(alpha.alphaMode, 'BLEND')
  assert.ok(alpha.doubleSided)
  assert.ok(Math.abs(alpha.pbrMetallicRoughness.baseColorFactor[3] - palette.Canopy[4]) < 1e-5)
  for (const name of ['Porcelain', 'Tangerine', 'Flight', 'Patina', 'Ginger', 'Flyaway', ...(expected.paints ?? []), ...Object.keys(finish.maps)]) {
    const material = g.materials.find(m => m.name === name)
    const pbr = material.pbrMetallicRoughness
    assert.ok(material.normalTexture && pbr.baseColorTexture && pbr.metallicRoughnessTexture,
      'Incomplete surface ' + name)
  }
  const hide = g.materials.find(m => m.name === "Commando.Hide")
  assert.ok(hide?.normalTexture && hide.pbrMetallicRoughness.baseColorTexture, "Missing muzzle maps")
  assert.ok(g.images.every(image => image.bufferView !== undefined && !image.uri), 'Textures must be packed')

  let triangles = 0
  const xyz = [[], [], []]
  const attached = new Set()
  const loaded = new Map()
  const releases = mounts(type, stores)
  for (const m of g.meshes) for (const p of m.primitives) {
    triangles += g.accessors[p.indices].count / 3
    for (const [i, values] of xyz.entries()) {
      const positions = g.accessors[p.attributes.POSITION]
      values.push(positions.min[i], positions.max[i])
    }
    for (const key of ['NORMAL', 'TEXCOORD_0', 'JOINTS_0', 'WEIGHTS_0']) {
      assert.ok(p.attributes[key] !== undefined, 'Missing ' + key + ' on ' + m.name)
    }
    const id = g.accessors[p.attributes.JOINTS_0]
    const weight = g.accessors[p.attributes.WEIGHTS_0]
    const a = g.bufferViews[id.bufferView], b = g.bufferViews[weight.bufferView]
    const size = id.componentType === 5121 ? 1 : 2
    assert.equal(weight.componentType, 5126)
    for (let i = 0; i < id.count; i++) for (let k = 0; k < 4; k++) {
      const jointOffset = (a.byteOffset ?? 0) + (id.byteOffset ?? 0) + i * (a.byteStride ?? 4 * size) + k * size
      const weightOffset = (b.byteOffset ?? 0) + (weight.byteOffset ?? 0) + i * (b.byteStride ?? 16) + k * 4
      if (binary.readFloatLE(weightOffset) > 0) {
        const key = joints[binary.readUIntLE(jointOffset, size)]
        attached.add(key)
        if (key.startsWith('rack_')) {
          if (!loaded.has(key)) loaded.set(key, new Set())
          const material = g.materials[p.material].name
          loaded.get(key).add(material)
          const n = Number(key.slice(5)) - 1
          // The orange socket includes a leaf. The Tangent also carries its
          // pylon on this joint. Only the fruit and missile determine release.
          const shell = n < orange.carried[type] ? material === 'Orange' :
            ['Tangerine', 'Orange', 'Butter', 'Titanium', 'Leaf'].includes(material)
          if (shell && n < stores) {
            const positions = g.accessors[p.attributes.POSITION]
            measureStation(releases[n], positions, g.bufferViews[positions.bufferView], binary, i)
          }
        }
      }
    }
  }
  for (const key of names) assert.ok(attached.has(key), 'Unweighted control ' + key)
  for (const [i, key] of racks.entries()) {
    assert.equal(loaded.has(key), i < stores, type + ' unexpected store at ' + key)
    if (i >= stores) continue
    const { aim, size, lo, hi } = releases[i]
    assert.ok(aim.every((v, j) => Math.abs((lo[j] + hi[j]) * .5 - v) < limits.bind_m),
      type + ' released object jumps at ' + key)
    assert.ok(Math.abs(hi[2] - lo[2] - size) < limits.bind_m, type + ' mounted length at ' + key)
    assert.ok(loaded.get(key).has('Orange'), 'Missing store ' + key)
    assert.equal(loaded.get(key).has('Tangerine'), i >= orange.carried[type], 'Wrong store ' + key)
  }
  const span = axis => Math.max(...xyz[axis]) - Math.min(...xyz[axis])
  // Allow millimetres for surface stencils, formation lamps and panel lips.
  assert.ok(Math.abs(span(0) - expected.span) < .01)
  assert.ok(Math.abs(span(2) - expected.length) < .01)
  assert.ok(Math.abs(Math.min(...xyz[1]) - expected.gear_ground) < .0001, 'Wheel contact changed')
  return { triangles, vertices, controls: joints.length, expressions: pilotKeys.length, maps: g.images.length }
}

const fleet = json('data/art/vessels.json')

function reviewFlightRig (g, binary, name, joints, controls, primitives) {
  const attached = new Set()
  let gusset = false
  for (const { attributes: attrs } of primitives) {
    const ids = decode(g, binary, attrs.JOINTS_0)
    const weights = decode(g, binary, attrs.WEIGHTS_0)
    assert.equal(ids.length, weights.length)
    for (const [i, row] of weights.entries()) {
      assert.ok(Math.abs(row.reduce((a,b) => a+b) - 1) < 1e-5)
      const parents = ids[i].filter((id, k) => row[k] > 0).map(id => joints[id].name)
      for (const parent of parents) attached.add(parent)
      if (parents.includes('front') && parents.includes('rear')) gusset = true
    }
    for (const key of ['NORMAL', 'TEXCOORD_0', 'POSITION'])
      assert.equal(decode(g, binary, attrs[key]).length, ids.length)
  }
  for (const key of controls)
    if (key !== 'root') assert.ok(attached.has(key), name + ' has an unweighted ' + key)
  const from = label => json('data/missions/' + label + '.json')
  const { swan, guide, big_peel: sub } = fleet.hulls
  if (name === 'guide') {
    assert.ok(![...attached].some(n => n.startsWith('rack_')), 'Guide cannot carry stores')
    assert.equal(guide.body[0], from('thread-the-needle').flight.guide_radius_m)
  } else if (name === 'swan') {
    const [solo, pair, finale] = from('swan-song').beats
    for (const target of [...solo.wave, ...pair.wave]) assert.equal(swan.body[0], target.radius_m)
    assert.ok(finale.wave[0].radius_m > swan.body[0])
  } else if (fleet.boats[name]) {
    const { pressure } = json('data/weapons.json')
    const plan = from(name === 'barge' ? 'high-tide' : 'going-bananas')
    const poses = plan.beats.flatMap(b => b.wave ?? []).filter(v => v.kind === name)
    assert.ok(poses.length, name + ' missing from the water course')
    for (const { radius_m: radius } of poses) {
      if (name === 'barge') {
        for (const [i, key] of ['front', 'rear'].entries())
          assert.deepEqual(fleet.hulls.barge[key], [radius, 0, (1-2*i)*radius*pressure.chamber_spacing, 0])
      } else assert.deepEqual(fleet.hulls.peelboat.body, [radius, 0, 0, 0])
    }
    if (name === 'barge') assert.ok(gusset, 'The two pressure bags need a flexible joint')
    const deck = joints.find(j => j.name === (name === 'barge' ? 'front' : 'body'))
    const seated = deck.children.map(i => g.nodes[i].name)
    const moving = g.animations.find(a => a.name === 'idle').channels.map(c => g.nodes[c.target.node].name)
    for (const key of ['crew', ...fleet.boats[name].controls]) {
      assert.ok(seated.includes(key), name + ' floating ' + key)
      if (key !== 'propeller') assert.ok(moving.includes(key), name + ' missing motion on ' + key)
    }
  } else if (name === 'big_peel') {
    const { pressure } = json('data/weapons.json')
    const [{ radius_m: radius }] = from('going-bananas').beats.at(-1).wave
    for (const [i, key] of ['front','center','rear'].entries())
      assert.deepEqual(sub[key], [radius, 0, (1-i)*2*radius*pressure.chamber_spacing, 0])
  }
}

export function reviewVessel(bytes, name) {
  const { gltf: g, binary } = parse(bytes)
  assert.ok(bytes.length <= fleet.max_bytes, name + ' exceeds the transfer budget')
  const hulls = fleet.hulls[name]
  const joints = g.skins[0].joints.map(i => g.nodes[i])
  const required = ['root', ...Object.keys(hulls)]
  if (name !== 'duck') required.push('crew', 'wave')
  const boat = fleet.boats[name]
  if (boat) required.push(...boat.controls)
  if (['pith', 'juicebox', 'rindcraft', 'big_peel'].includes(name)) required.push('propeller')
  if(name==='swan') required.push('neck','wing_L','wing_R','crown')
  if(name==='big_peel') required.push('periscope','rudder','captain','mate')
  if(name==='guide') required.push('elevon_L','elevon_R','rudder_L','rudder_R','canopy','nozzle')
  for (const key of required) assert.ok(joints.some(n => n.name === key), name + ' missing ' + key)
  for (const [key, [, x, y, z]] of Object.entries(hulls)) {
    const joint = joints.find(node => node.name === key)
    const offset = joint.translation ?? [0, 0, 0]
    assert.ok([x, z, -y].every((v, i) => Math.abs(v - offset[i]) < 1e-4), name + ' moved pivot ' + key)
  }
  assert.ok(g.animations.some(a => a.name === 'idle' && a.channels.length), name + ' missing idle')
  const primitives = g.meshes.flatMap(m => m.primitives)
  if (name === 'juicebox') for (const p of primitives) {
    const { min, max } = g.accessors[p.attributes.POSITION]
    assert.ok(min.every((v, i) => v >= tanker.low_m[i] && max[i] <= tanker.high_m[i]),
      'Juice Box exceeds the refill clearance envelope')
  }
  assert.ok(primitives.length <= fleet.max_draws, name + ' exceeds the draw budget')
  for (const p of primitives) for (const key of ['NORMAL', 'TEXCOORD_0', 'JOINTS_0', 'WEIGHTS_0'])
    assert.ok(p.attributes[key] !== undefined, name + ' missing ' + key)
  const mapped = boat?.maps ?? (fleet.theater[name] ? ['Panel'] : [])
  assert.equal(g.images.length, 1 + mapped.length * 2, name + ' maps')
  assert.ok(g.images.every(im=>im.bufferView!==undefined&&!im.uri))
  if (mapped.length) reviewFlightRig(g, binary, name, joints, required, primitives)
  for (const paint of mapped) {
    const panel = g.materials.find(m => m.name === paint)
    assert.ok(panel?.normalTexture && panel.pbrMetallicRoughness.baseColorTexture)
    assert.ok(panel.pbrMetallicRoughness.metallicRoughnessTexture)
  }
  return { draws: primitives.length, bytes: bytes.length }
}

const briefing = json('data/art/briefing.json')
const clay = json('data/art/clay.json')
const durations = json('data/art/cast.json').motion

export function reviewOfficer (bytes) {
  const { gltf: g, binary } = parse(bytes)
  inspectFlight({ gltf: g, binary }, true)
  assert.ok(bytes.length <= briefing.marmalade.transfer_bytes, 'Colonel transfer budget')
  assert.equal(g.skins.length, 1)
  const bones = g.skins[0].joints.map(i => g.nodes[i].name)
  for (const name of ['root', 'hips', 'spine', 'neck', 'head', 'jaw', 'eye_L', 'eye_R',
    'ear_L', 'ear_R', 'hand_L', 'hand_R', 'foot_L', 'foot_R']) {
    assert.ok(bones.includes(name), 'Colonel missing control ' + name)
  }
  const face = g.nodes.find(n => n.name === 'Marmalade.Face')
  assert.equal(face.skin, 0)
  assert.deepEqual(new Set(g.meshes[face.mesh].extras.targetNames), new Set(pilotKeys))
  assert.ok(g.meshes[face.mesh].weights.every(w => w === 0), 'Colonel face must start neutral')
  for (const name of ['idle', 'walk', 'salute']) {
    const clip = g.animations.find(c => c.name === name)
    assert.ok(clip?.channels.length, 'Colonel missing ' + name)
    const seconds = Math.max(...clip.samplers.map(s => g.accessors[s.input].max[0]))
    assert.ok(Math.abs(seconds - durations[name] / briefing.fps) < 1e-5, name + ' duration')
  }
  let vertices = 0
  for (const part of g.meshes.flatMap(m => m.primitives)) {
    const { JOINTS_0, WEIGHTS_0, POSITION, TEXCOORD_0 } = part.attributes
    const ids = g.accessors[JOINTS_0], weights = g.accessors[WEIGHTS_0]
    const a = g.bufferViews[ids.bufferView], b = g.bufferViews[weights.bufferView]
    assert.equal(ids.count, g.accessors[POSITION].count)
    assert.equal(weights.count, ids.count)
    assert.equal(g.accessors[TEXCOORD_0].count, ids.count)
    assert.ok([5121, 5123].includes(ids.componentType))
    assert.equal(weights.componentType, 5126)
    const size = ids.componentType === 5121 ? 1 : 2
    for (let j = 0; j < ids.count; j++) {
      let total = 0
      for (let k = 0; k < 4; k++) {
        const id = (a.byteOffset ?? 0) + (ids.byteOffset ?? 0) + j * (a.byteStride ?? 4 * size) + k * size
        const w = (b.byteOffset ?? 0) + (weights.byteOffset ?? 0) + j * (b.byteStride ?? 16) + k * 4
        assert.ok(binary.readUIntLE(id, size) < bones.length)
        const value = binary.readFloatLE(w)
        assert.ok(value >= 0 && value <= 1)
        total += value
      }
      assert.ok(Math.abs(total - 1) < 1e-5, 'Colonel skin weight')
    }
    vertices += ids.count
  }
  assert.ok(g.materials.find(m => m.name === 'Camo')?.normalTexture)
  const neck = g.meshes.find(m => m.name === 'Marmalade.Neck')
  for (const p of neck.primitives) {
    const coat = g.materials[p.material]
    assert.ok(coat.normalTexture && coat.pbrMetallicRoughness.baseColorTexture, 'Plain neck material')
  }
  return { vertices, controls: bones.length, expressions: pilotKeys.length, bytes: bytes.length }
}

// A capped tube may end just short of a post even when the overall bounds
// are right. Trace an actual welded strip through the elbow on both sides.
// Merge identical positions at split UV, normal and paint boundaries.
function inspectHandrails (parts, g, values) {
  const joints = new Map()
  for (const part of parts) {
    const xyz = values(part.attributes.POSITION, 5126, 3)
    const kind = g.accessors[part.indices].componentType
    assert.ok(kind === 5123 || kind === 5125)
    const corners = values(part.indices, kind, 1)
    const points = []
    for (let i = 0; i < xyz.length; i += 3) {
      const [x, y, z] = xyz.subarray(i, i + 3)
      const key = [x, y, z].join(',')
      if (!joints.has(key)) joints.set(key, { x, y, z, edges: new Set() })
      points.push(joints.get(key))
    }
    for (let i = 0; i < corners.length; i += 3) {
      const [a, b, c] = corners.subarray(i, i + 3)
      for (const [p, q] of [[a, b], [b, c], [c, a]]) {
        points[p].edges.add(points[q])
        points[q].edges.add(points[p])
      }
    }
  }
  const { platform: [length, width, height], handrail: h, rail } = briefing.equipment
  const base = height - h.drop
  const end = length * (h.end - 0.5)
  for (const side of [-1, 1]) {
    const z = side * width * h.edge
    const reached = new Set([...joints.values()].filter(p => Math.abs(p.y - base) < 1e-5 &&
      Math.hypot(p.x - end, p.z - z) <= h.post + 1e-5))
    for (const p of reached) for (const q of p.edges) reached.add(q)
    assert.ok([...reached].some(p => p.y > base + rail && p.x < end - h.return &&
      Math.abs(p.z - z) <= h.radius), 'Gap above the boarding stairs post at z = ' + z)
  }
}

export function reviewStatic (bytes, name) {
  const { gltf: g, binary } = parse(bytes)
  assert.ok(!g.skins?.length && !g.animations?.length)
  const parts = g.meshes.flatMap(m => m.primitives)
  assert.ok(parts.length)
  for (const p of parts) {
    const position = g.accessors[p.attributes.POSITION]
    assert.ok(position.count >= 3 && g.accessors[p.indices].count % 3 === 0)
    assert.equal(g.accessors[p.attributes.NORMAL].count, position.count)
    assert.ok([...position.min, ...position.max].every(Number.isFinite))
  }
  const values = (index, type, components) => {
    const entry = g.accessors[index]
    const view = g.bufferViews[entry.bufferView]
    assert.equal(entry.componentType, type)
    assert.equal(entry.type, components === 1 ? 'SCALAR' : 'VEC3')
    assert.ok(!view.byteStride && !entry.byteOffset)
    const offset = (view.byteOffset ?? 0) + binary.byteOffset
    const ArrayType = type === 5126 ? Float32Array : type === 5123 ? Uint16Array : Uint32Array
    const count = entry.count * components
    assert.equal(view.byteLength, count * ArrayType.BYTES_PER_ELEMENT)
    return new ArrayType(binary.buffer, offset, count)
  }
  if (name.startsWith('film-')) {
    assert.equal(g.nodes.length, 1)
    assert.deepEqual(g.nodes[0], { name: name.slice(5), mesh: 0 }, 'Raw metre-space root required')
    assert.ok(!g.images?.length && parts.length <= clay.palette.length)
    for (const p of parts) {
      const xyz = values(p.attributes.POSITION, 5126, 3)
      const normal = values(p.attributes.NORMAL, 5126, 3)
      const type = g.accessors[p.indices].componentType
      assert.ok(type === 5123 || type === 5125)
      assert.ok(values(p.indices, type, 1).every(i => i * 3 < xyz.length))
      assert.ok(xyz.every(Number.isFinite))
      for (let i = 0; i < normal.length; i += 3) {
        const length = Math.hypot(normal[i], normal[i + 1], normal[i + 2])
        assert.ok(Math.abs(length - 1) < 1e-5, 'Proxy normals must be finite unit vectors')
      }
      const [r, g0, b] = g.materials[p.material].pbrMetallicRoughness.baseColorFactor
      assert.ok(r === g0 && b === r && clay.palette.includes(r))
    }
  }
  if (name === 'stairs') {
    inspectHandrails(parts, g, values)
    const top = Math.max(...parts.map(p => g.accessors[p.attributes.POSITION].max[1]))
    const floor = Math.min(...parts.map(p => g.accessors[p.attributes.POSITION].min[1]))
    const deck = briefing.actor.position[1] - briefing.stairs.position[1]
    assert.ok(Math.abs(floor) < .005 && top > deck)
    assert.ok(Math.abs(deck - briefing.equipment.platform[2]) < 1e-6)
  }
  return { draws: parts.length, bytes: bytes.length }
}

function publish(name) {
  const source = 'art/export/' + name + '.glb'
  const zone = fleet.theater[name]
  const destination = (zone ? 'theaters/'+zone+'/' : '')+'models/'+name+'.glb'
  let bytes = readFileSync(source)
  // CI fetches only the model paths the starter imports. Validate their actual
  // bytes against the original artist export even in a pointer-only checkout.
  if (process.argv.includes('--check') && bytes.toString('ascii',0,4)!=='glTF') {
    const pointer = /^version https:\/\/git-lfs\.github\.com\/spec\/v1\noid sha256:([a-f0-9]{64})\nsize (\d+)\n?$/.exec(bytes.toString())
    assert.ok(pointer,'Missing or malformed LFS export '+source)
    bytes = readFileSync(destination)
    assert.equal(bytes.length, Number(pointer[2]), destination+' size')
    assert.equal(createHash('sha256').update(bytes).digest('hex'), pointer[1], destination+' differs from '+source)
  }
  if (Object.hasOwn(planes, name)) reviewLivery(bytes, name)
  const result = Object.hasOwn(planes, name) ? review(bytes, name) :
    name === 'marmalade' ? reviewOfficer(bytes) :
    fleet.hulls[name] ? reviewVessel(bytes, name) : reviewStatic(bytes, name)
  for (const suffix of ['', '.prov.yaml']) {
    const content = suffix ? readFileSync(source + suffix) : bytes
    const out = destination + suffix
    if (existsSync(out) && readFileSync(out).equals(content)) continue
    assert.ok(!process.argv.includes('--check'), out + ' is stale. Run pnpm art.')
    mkdirSync(dirname(out), {recursive:true})
    writeFileSync(out, content)
  }
  console.log(name, result)
  return bytes.length
}

if (resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  for (const name of [...Object.keys(planes), ...Object.keys(fleet.hulls), 'marmalade', 'stairs']) publish(name)
  const names = [...Object.keys(clay.samples), ...Object.keys(clay.figures)]
  const references = json('data/art/previs.json')
  const used = [...references.cameras, ...references.movers].map(s => s.model)
  assert.deepEqual(new Set(used), new Set(names.map(name => 'film-' + name + '.glb')))
  const bytes = names.reduce((sum, name) => sum + publish('film-' + name), 0)
  assert.ok(bytes <= briefing.proxy_bytes, 'Fallback model transfer budget')
  console.log('Previsualization bytes', bytes)
}
