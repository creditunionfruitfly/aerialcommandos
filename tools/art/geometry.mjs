// Test the exported data after the GLB exporter has split corners at seams.
import { strict as assert } from 'node:assert'
import { readFileSync } from 'node:fs'

const { limits, aircraft, local } = JSON.parse(readFileSync('data/art/fit.json', 'utf8'))
const { boss } = JSON.parse(readFileSync('data/flight/act-one.json'))
const gesture = JSON.parse(readFileSync('data/art/gesture.json'))

const { camera } = JSON.parse(readFileSync('data/play.json'))
const { range } = JSON.parse(readFileSync('data/cameras.json'))
const tests = JSON.parse(readFileSync('data/art/looks.json'))
const rig = JSON.parse(readFileSync('data/art/rig.json'))
// Keep the Blender frustum sweep in sync with the cameras the player uses.
assert.deepEqual(tests.shoulder, [camera.shoulder, camera.shoulder_aim, range.fov_min_deg])
assert.deepEqual(tests.pilot, [camera.pilot, camera.pilot_aim, camera.pilot_fov])
assert.equal(tests.coverage.widest_deg, range.fov_max_deg)
assert.equal(tests.coverage.look_bank, rig.look_bank)
assert.equal(tests.coverage.lean_m, camera.lean_m)
assert.equal(tests.coverage.canopy_margin_m, camera.canopy_margin_m)
const eyes = [
  { point: camera.pilot, guard: range.near_m + camera.canopy_margin_m },
  ...[-1, 0, 1].map(side => {
    const [x, y, z] = camera.shoulder
    return { point: [x, y + side * camera.lean_m, z], guard: camera.canopy_margin_m }
  })
]

export function decode (g, bytes, index) {
  const a = g.accessors[index]
  const components = { SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4, MAT4: 16 }[a.type]
  const result = Array.from({ length: a.count }, () => Array(components).fill(0))
  function field (spec, type, count, width) {
    const view = g.bufferViews[spec.bufferView]
    const size = { 5121: 1, 5123: 2, 5125: 4, 5126: 4 }[type]
    assert.ok(size && count && width, 'Unexpected accessor type or size')
    const step = view.byteStride ?? width * size
    const first = spec.byteOffset ?? 0
    assert.ok(first + (count - 1) * step + width * size <= view.byteLength, 'Accessor outside buffer view')
    return (i, j) => {
      const p = (view.byteOffset ?? 0) + first + step * i + size * j
      const value = type === 5126 ? bytes.readFloatLE(p) : bytes.readUIntLE(p, size)
      assert.ok(Number.isFinite(value), 'Nonfinite data in accessor ' + index)
      return value
    }
  }
  if (a.bufferView !== undefined) {
    const read = field(a, a.componentType, a.count, components)
    for (let i = 0; i < a.count; i++) for (let j = 0; j < components; j++) result[i][j] = read(i, j)
  }
  if (a.sparse) {
    const { count, indices, values } = a.sparse
    const slot = field(indices, indices.componentType, count, 1)
    const read = field(values, a.componentType, count, components)
    let previous = -1
    for (let i = 0; i < count; i++) {
      const k = slot(i, 0)
      assert.ok(k > previous && k < a.count, 'Invalid sparse index on accessor ' + index)
      for (let j = 0; j < components; j++) result[k][j] = read(i, j)
      previous = k
    }
  }
  return result
}

function minus (a, b) {
  return a.map((v, i) => v - b[i])
}

function cross (a, b) {
  return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]
}

function dot (a, b) {
  return a.reduce((sum, value, i) => sum + value * b[i], 0)
}

// Every component of the flight model follows a single joint per face.
// Reject detached cards and nearly collapsed wedges even when indices differ.
export function inspectFlight ({ gltf: g, binary }, officer = false) {
  const read = i => decode(g, binary, i)
  const seen = new Set()
  const contact = { head: Infinity, jaw: Infinity }
  let rim = 0
  let count = 0
  for (const skin of g.skins) {
    const bind = read(skin.inverseBindMatrices)
    assert.equal(bind.length, skin.joints.length)
    assert.ok(skin.joints.every(index => g.nodes[index]))
    if (officer) continue
    for (const [name, pivot] of Object.entries(aircraft)) {
      const id = skin.joints.findIndex(index => g.nodes[index].name === name)
      assert.ok(id >= 0, 'Missing joint ' + name)
      const offset = g.nodes[skin.joints[id]].translation
      assert.ok(pivot.every((v, axis) => Math.abs(v + bind[id][12 + axis]) < limits.bind_m), name + ' pivot')
      if (local[name]) assert.ok(local[name].every((v, axis) => Math.abs(v - offset[axis]) < limits.bind_m), name + ' local')
    }
  }
  for (const node of g.nodes.filter(n => n.mesh !== undefined)) {
    const mesh = g.meshes[node.mesh]
    assert.notEqual(mesh.name, 'Tangent.Groom', 'Cockpit fur belongs in the surface bake')
    const names = g.skins[node.skin].joints.map(i => g.nodes[i].name)
    const bones = names.length
    for (const primitive of mesh.primitives) {
      const { POSITION, NORMAL, TEXCOORD_0, JOINTS_0, WEIGHTS_0 } = primitive.attributes
      const p = read(POSITION), n = read(NORMAL), uv = read(TEXCOORD_0)
      const joints = read(JOINTS_0), weights = read(WEIGHTS_0)
      const info = mesh.name + ' / ' + g.materials[primitive.material].name
      const rigid = !officer || mesh.name !== 'Marmalade.Uniform'
      assert.equal(primitive.mode ?? 4, 4, info)
      assert.ok([n, uv, joints, weights].every(a => a.length === p.length), info)
      count += p.length
      const key = []
      for (let i = 0; i < p.length; i++) {
        assert.ok(Math.abs(dot(n[i], n[i]) - 1) < limits.normal_squared, info + ' normal ' + i)
        assert.ok(joints[i].every(j => Number.isInteger(j) && j >= 0 && j < bones), info + ' joint ' + i)
        assert.ok(weights[i].every(w => w >= 0 && w <= 1), info + ' weight ' + i)
        assert.ok(Math.abs(weights[i].reduce((a, b) => a + b) - 1) < limits.weight_sum, info + ' weight sum ' + i)
        if (rigid) assert.equal(weights[i][0], 1, info + ' rigid binding ' + i)
        // Check the two independent lip anchors and outer thread against
        // the actual weighted vertices used by the boss gesture.
        const joint = names[joints[i][0]]
        if (!officer && (joint === 'head' || joint === 'jaw')) {
          const lip = joint === 'head' ? boss.raised_lip : boss.lower_lip
          const gap = Math.hypot(...minus(minus(p[i], aircraft.head), lip))
          contact[joint] = Math.min(contact[joint], gap)
        }
        if (!officer && joint === 'bottle') {
          const [x, y, z] = minus(minus(p[i], aircraft.bottle), gesture.bottle_spout)
          if (Math.abs(y) <= gesture.pellet_diameter) rim = Math.max(rim, Math.hypot(x, z))
        }
        key.push(p[i].map(v => Math.round(v / limits.duplicate_quantization_m)).join(':'))
      }
      for (const target of primitive.targets ?? []) {
        assert.equal(read(target.POSITION).length, p.length, info + ' morph count')
      }
      const index = read(primitive.indices).flat()
      assert.equal(index.length % 3, 0)
      for (let i = 0; i < index.length; i += 3) {
        const ids = index.slice(i, i + 3)
        const message = info + ' triangle ' + (i / 3)
        assert.ok(ids.every(v => Number.isInteger(v) && v >= 0 && v < p.length), message + ' index')
        const [a, b, c] = ids.map(id => p[id])
        const ab = minus(b, a), ac = minus(c, a), bc = minus(c, b)
        const face = cross(ab, ac)
        const longestSquared = Math.max(dot(ab, ab), dot(ac, ac), dot(bc, bc))
        const doubleArea = Math.hypot(...face)
        assert.ok(doubleArea > limits.minimum_double_area_m2 && doubleArea >= limits.minimum_altitude_to_side * longestSquared, message + ' sliver')
        if (g.materials[primitive.material].name === 'Canopy') {
          assert.equal(g.materials[primitive.material].alphaMode,'BLEND',message)
          for (const { point, guard } of eyes) {
            // The shoulder sits inside outward glass. Only its exterior can
            // draw (art::bind). A positive signed gap across the entire lean
            // keeps these faces culled. Opaque parts must also clear the near
            // plane in check_views.py. The pilot camera keeps both margins.
            const ray = minus(a, point)
            if (Math.min(Math.hypot(...ray), Math.hypot(...minus(b, point)),
                         Math.hypot(...minus(c, point))) > limits.camera_check_m) continue
            const clearance = dot(ray, face) / doubleArea
            assert.ok(clearance > guard, message + ' camera margin ' + clearance)
          }
        }
        assert.ok(ids.every(v => dot(face, n[v]) >= 0), message + ' winding')
        if (rigid) assert.ok(ids.every(v => joints[v][0] === joints[ids[0]][0]), message + ' split binding')
        const outline = ids.map(v => key[v]).sort().join('|')
        assert.ok(!seen.has(outline), message + ' duplicate surface')
        seen.add(outline)
      }
    }
  }
  if (!officer) {
    assert.ok(contact.head < gesture.sip_slack_m, 'Upper lip moved off its pouring contact')
    assert.ok(contact.jaw < gesture.sip_slack_m, 'Lower lip moved off its pouring contact')
    assert.ok(Math.abs(rim - boss.rim_m) < gesture.sip_slack_m, 'Bottle thread changed radius')
  }
  return count
}

// Project the atlas back into metres on the exported instrument faces.
// This detects a vertical flip, a swapped tile, and a detached moving pivot.
export function inspectInstruments ({ gltf: g, binary }, dials) {
  const index = g.materials.findIndex(m => m.name === 'Card')
  assert.ok(index >= 0, 'Missing instrument inserts')
  const card = g.materials[index]
  const ink = g.textures[card.pbrMetallicRoughness.baseColorTexture.index].source
  assert.equal(g.images[ink].name, 'Instruments')
  assert.equal(g.textures[card.emissiveTexture.index].source, ink)
  assert.ok(card.emissiveFactor.every(v => Math.abs(v - dials.emission) < limits.normal_squared))
  const mesh = g.meshes.find(m => m.name === 'Tangent.Airframe')
  const faces = mesh.primitives.filter(p => p.material === index)
  assert.equal(faces.length, 1)
  const { POSITION, NORMAL, TEXCOORD_0 } = faces[0].attributes
  const positions = decode(g, binary, POSITION)
  const normals = decode(g, binary, NORMAL)
  const coordinates = decode(g, binary, TEXCOORD_0)
  const axes = ['speed', 'height', 'heading', 'rpm'].map(name =>
    g.nodes.find(n => n.name === 'needle_' + name).translation.slice(0, 2))
  axes.push(dials.scan_center_m, dials.repeater_center_m)
  const seen = new Set()
  const fraction = 1 - 2 * dials.padding / dials.size
  for (const [i, [u, v]] of coordinates.entries()) {
    const x = u * dials.columns, y = (1 - v) * dials.rows
    const id = Math.floor(x) + dials.columns * Math.floor(y)
    const face = id === 5 ? 1 : 2
    assert.ok(normals[i][face] > 1 - limits.normal_squared, 'Instrument facing ' + id)
    const r = id === 5 ? dials.repeater_radius_m : dials.card_radius_m
    const [w, h] = id === 4 ? dials.radar_m : [2 * r, 2 * r]
    const [a, b] = axes[id]
    const [right, up, rear] = positions[i]
    const dx = x % 1 - 0.5, dy = y % 1 - 0.5
    assert.ok(Math.max(Math.abs(dx), Math.abs(dy)) <= 0.5 * fraction + limits.normal_squared, 'Atlas bleed')
    assert.ok(Math.abs(a + w * dx / fraction - right) < dials.projection_tolerance_m, 'Instrument X ' + id)
    assert.ok(Math.abs(b + h * dy / fraction - (id === 5 ? -rear : up)) < dials.projection_tolerance_m, 'Instrument Y ' + id)
    seen.add(id)
  }
  assert.deepEqual(seen, new Set([0, 1, 2, 3, 4, 5]))
}
