// Read the very same bytes that will be copied to models/. No Blender install needed.
import { strict as assert } from 'node:assert'
import { inspectFlight } from './geometry.mjs'
import { readFileSync, writeFileSync, existsSync } from 'node:fs'
import { resolve } from 'node:path'
import { fileURLToPath } from 'node:url'

const json = file => JSON.parse(readFileSync(file, 'utf8'))
const { Tangent: expected, palette } = json('data/art/design.json')
const head = json('data/art/head.json')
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

export function review(bytes) {
  const { gltf: g, binary } = parse(bytes)
  const vertices = inspectFlight({ gltf: g, binary })
  const joints = g.skins[0].joints.map(i => g.nodes[i].name)
  const paired = ['elevon', 'rudder', 'flap', 'eye', 'cheek', 'upperarm', 'forearm', 'hand', 'thigh', 'shin', 'foot']
  const names = ['root', 'gear', 'gear_doors', 'nozzle', 'airbrake', 'belt', 'canopy', 'stick', 'pedals',
    'throttle', 'needle_height', 'needle_speed', 'needle_rpm', 'needle_heading', 'head', 'jaw',
    'bottle', 'cap', 'fill', ...paired.flatMap(name => [name + '_L', name + '_R'])]
  const racks = Array.from({ length: 24 }, (_, i) => 'rack_' + String(i + 1).padStart(2, '0'))
  for (const key of [...names, ...racks]) assert.ok(joints.includes(key), 'Missing control ' + key)
  assert.ok(g.animations.some(a => a.name === 'idle' && a.channels.length))
  const node = g.nodes.find(n => n.name === 'Tangent.Face')
  assert.equal(node.skin, 0)
  const face = g.meshes[node.mesh]
  assert.deepEqual(new Set(face.extras.targetNames), new Set(pilotKeys))
  assert.ok(face.weights.every(n => n === 0), 'The face must be neutral in the bind pose')
  face.extras.targetNames.forEach((key, i) => {
    const deltas = face.primitives.map(p => g.accessors[p.targets[i].POSITION])
    assert.ok(deltas.some(a => a.max.some((v, j) => v !== 0 || a.min[j] !== 0)), 'Empty shape ' + key)
  })

  const alpha = g.materials.find(m => m.name === 'Canopy')
  assert.equal(alpha.alphaMode, 'BLEND')
  assert.ok(alpha.doubleSided)
  assert.ok(Math.abs(alpha.pbrMetallicRoughness.baseColorFactor[3] - palette.Canopy[4]) < 1e-5)
  for (const name of ['Porcelain', 'Tangerine', 'Flight', 'Patina', 'Ginger', 'Flyaway']) {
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
      if (binary.readFloatLE(weightOffset) > 0) attached.add(joints[binary.readUIntLE(jointOffset, size)])
    }
  }
  // The remaining hardpoints are reserved for the two larger loadouts.
  for (const key of [...names, ...racks.slice(0, 12)]) assert.ok(attached.has(key), 'Unweighted control ' + key)
  const span = axis => Math.max(...xyz[axis]) - Math.min(...xyz[axis])
  // Allow millimetres for surface stencils, formation lamps and panel lips.
  assert.ok(Math.abs(span(0) - expected.span) < .01)
  assert.ok(Math.abs(span(2) - expected.length) < .01)
  assert.ok(Math.abs(Math.min(...xyz[1]) - expected.gear_ground) < .0001, 'Wheel contact changed')
  return { triangles, vertices, controls: joints.length, expressions: pilotKeys.length, maps: g.images.length }
}

const fleet = json('data/art/vessels.json')

export function reviewVessel(bytes, name) {
  const { gltf: g } = parse(bytes)
  assert.ok(bytes.length <= fleet.max_bytes, name + ' exceeds the transfer budget')
  const hulls = fleet.hulls[name]
  const joints = g.skins[0].joints.map(i => g.nodes[i])
  const required = ['root', ...Object.keys(hulls)]
  if (name !== 'duck') required.push('crew', 'wave')
  if (['pith', 'juicebox', 'rindcraft', 'peelboat'].includes(name)) required.push('propeller')
  for (const key of required) assert.ok(joints.some(n => n.name === key), name + ' missing ' + key)
  for (const [key, [, x, y, z]] of Object.entries(hulls)) {
    const joint = joints.find(node => node.name === key)
    const offset = joint.translation ?? [0, 0, 0]
    assert.ok([x, z, -y].every((v, i) => Math.abs(v - offset[i]) < 1e-4), name + ' moved pivot ' + key)
  }
  assert.ok(g.animations.some(a => a.name === 'idle' && a.channels.length), name + ' missing idle')
  const primitives = g.meshes.flatMap(m => m.primitives)
  assert.ok(primitives.length <= fleet.max_draws, name + ' exceeds the draw budget')
  for (const p of primitives) for (const key of ['NORMAL', 'TEXCOORD_0', 'JOINTS_0', 'WEIGHTS_0'])
    assert.ok(p.attributes[key] !== undefined, name + ' missing ' + key)
  assert.ok(g.images.length === 1 && g.images[0].bufferView !== undefined && !g.images[0].uri)
  return { draws: primitives.length, bytes: bytes.length }
}

function publish(name) {
  const source = 'art/export/' + name + '.glb'
  const destination = 'models/' + name + '.glb'
  const bytes = readFileSync(source)
  const result = name === 'tangent' ? review(bytes) : reviewVessel(bytes, name)
  for (const suffix of ['', '.prov.yaml']) {
    const content = suffix ? readFileSync(source + suffix) : bytes
    const out = destination + suffix
    if (existsSync(out) && readFileSync(out).equals(content)) continue
    assert.ok(!process.argv.includes('--check'), out + ' is stale. Run pnpm art.')
    writeFileSync(out, content)
  }
  console.log(name, result)
}

if (resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  for (const name of ['tangent', ...Object.keys(fleet.hulls)]) publish(name)
}
