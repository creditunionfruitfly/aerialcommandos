// Validate the complete wave input before writing either side of the
// shared physics / shader table. Values are eventually stored as floats.
const finite = value => Number.isFinite(value) && Number.isFinite(Math.fround(value))
const positive = value => finite(value) && Math.fround(value) > 0
function vector(name, values, test = finite) {
  if (!Array.isArray(values) || values.length !== 3 || !values.every(test))
    throw Error(name + ' needs three valid components')
}
function requirePositive(row, keys) {
  for (const key of keys) if (!positive(row[key])) throw Error(key + ' must be finite and positive')
}

function validateStyle({ field, mesh, surface, shore, review }) {
  requirePositive(review, ['lake_rms_m', 'gulf_rms_m', 'rms_fraction', 'axis_error_cycles', 'rebase_error_m'])
  if (review.rms_fraction >= 1 || review.axis_error_cycles >= .5) throw Error('Invalid spectrum tolerance')
  requirePositive(field, ['period_m', 'gravity', 'inner_m', 'outer_m', 'detail_m', 'level_m', 'iterations'])
  requirePositive(mesh, ['max_displacement_m', 'anchor_step_m', 'displace_below_m'])
  if (!(Number.isSafeInteger(field.iterations) && field.inner_m < field.outer_m &&
        field.detail_m < field.level_m && field.level_m < mesh.displace_below_m))
    throw Error('Invalid sea transition or iteration count')
  for (const key of ['front_east', 'front_south', 'front_wide', 'wind']) {
    const v = key === 'wind' ? surface[key] : field[key]
    vector(key, v)
    if (!(v[0] || v[1]) || !v[2]) throw Error(key + ' needs a direction and drift')
  }
  for (const key of ['bend_m', 'envelope']) vector(key, field[key], v => finite(v) && v >= 0)
  for (const key of ['broad', 'gust', 'fleck', 'choplets', 'grain']) {
    const axis = surface[key]
    vector(key, axis, v => Number.isSafeInteger(v) && Math.fround(v) === v)
    if (!(axis[0] || axis[1]) || axis[2] < 1)
      throw Error(key + ' must wrap through an integral number of cells on both world axes')
  }
  for (const key of ['chop', 'fine_gain', 'ripple_cross', 'micro_drift', 'foam']) vector(key, surface[key])
  vector('footprint_scale', surface.footprint_scale, positive)
  requirePositive(surface, ['detail_cutoff', 'ripple_frequency', 'trace_start_m', 'trace_end_m',
                             'trace_wide_m', 'trace_fade_m'])
  if (!(surface.trace_start_m < surface.trace_end_m && surface.trace_wide_m < surface.trace_fade_m &&
        finite(surface.patch_fade) && surface.patch_fade >= 0 && surface.patch_fade < 1))
    throw Error('Invalid water filter transition')
  for (const key of ['shore_span_m', 'shore_grade_m']) {
    const edge = shore[key]
    if (!Array.isArray(edge) || edge.length !== 2 || !edge.every(positive) || Math.fround(edge[0]) >= Math.fround(edge[1]))
      throw Error(key + ' needs increasing positive edges')
  }
  vector('shore_silt', shore.shore_silt, v => finite(v) && v >= 0 && v <= 1)
  if (!positive(shore.shore_roughness) || shore.shore_roughness > 1) throw Error('Invalid shore_roughness')
}

export function spectrum(lake, gulf, style) {
  validateStyle(style)
  const { field, mesh, review } = style
  for (const state of [lake, gulf]) {
    requirePositive(state, ['depth_m'])
    if (!Array.isArray(state.waves) || !state.waves.length) throw Error('Missing sea waves')
    for (const key of ['deep', 'shelf', 'absorption', 'reflection']) vector(key, state[key])
  }
  if (lake.waves.length !== gulf.waves.length) throw Error('Sea states must share a lattice')
  const turn = Math.PI * 2
  let maximum = 0, steep = 0
  const table = lake.waves.map((a, i) => {
    const b = gulf.waves[i]
    for (const wave of [a, b]) {
      requirePositive(wave, ['length_m', 'height_m'])
      if (!finite(wave.heading_deg) || !finite(wave.phase_rad) ||
          !finite(wave.steepness) || wave.steepness < 0) throw Error('Invalid carrier at wave ' + (i + 1))
    }
    if (i && a.length_m > lake.waves[i-1].length_m) throw Error('Sort waves by descending wavelength for filtering')
    for (const key of ['length_m', 'heading_deg', 'phase_rad', 'steepness']) {
      if (a[key] !== b[key]) throw Error('Cannot blend unaligned waves')
    }
    const angle = a.heading_deg * turn / 360
    const cycles = field.period_m / a.length_m
    const east = Math.sin(angle) * cycles, south = -Math.cos(angle) * cycles
    const x = Math.round(east), z = Math.round(south)
    const length = Math.hypot(x, z)
    // Length alone misses a rotated heading that rounds to the same axes.
    if (!length || Math.max(Math.abs(x - east), Math.abs(z - south)) > review.axis_error_cycles ||
        Math.abs(field.period_m / length - a.length_m) > 1e-6)
      throw Error('Wave ' + (i + 1) + ' heading or length misses the phase lattice')
    const k = turn * length / field.period_m
    const speed = depth => Math.sqrt(field.gravity * k * Math.tanh(k * depth))
    const amplitude = Math.max(a.height_m, b.height_m) / 2
    steep += amplitude * a.steepness * k
    maximum += amplitude * Math.hypot(1, a.steepness)
    const row = [x / length, z / length, k, a.phase_rad, a.steepness, a.height_m / 2, b.height_m / 2,
                 speed(lake.depth_m), speed(gulf.depth_m)]
    if (!row.every(finite)) throw Error('Wave cannot be stored in the float table')
    return row
  })
  // A bound on the horizontal derivative also covers the moving sets.
  // Bound the carrier slope, coordinate stretch and both amplitude gradients.
  const [mean, swell, cross] = field.envelope
  const [east, south, wide] = [field.front_east, field.front_south, field.front_wide].map(([x, z]) => Math.hypot(x, z))
  const [dx, dz, dw] = field.bend_m
  const gain = mean + swell + cross
  const stretch = 1 + Math.hypot(dx * east, dz * south) + Math.SQRT2 * dw * wide
  const growth = swell * wide + cross * (east + south)
  steep = steep * gain * stretch + maximum * growth
  maximum *= gain
  if (!(mean > swell + cross && steep < 1 && maximum <= mesh.max_displacement_m))
    throw Error('Folded wave or incorrect bounds')
  // Independent phases have mean square 1/2. The crosswind term
  // multiplies two sine fronts, so its mean square is 1/4.
  const envelopePower = mean ** 2 + swell ** 2 / 2 + cross ** 2 / 4
  const rms = (state, target) => {
    const power = state.waves.reduce((sum, wave) => sum + (wave.height_m / 2) ** 2, 0)
    const result = Math.sqrt(power * envelopePower / 2)
    if (Math.abs(result - target) > target * review.rms_fraction) throw Error('Wave RMS outside the design range')
    return result
  }
  return { table, maximum, lakeRms: rms(lake, review.lake_rms_m), gulfRms: rms(gulf, review.gulf_rms_m) }
}
