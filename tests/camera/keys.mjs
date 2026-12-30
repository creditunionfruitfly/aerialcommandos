// A separate diagnostic target keeps both the set and news cameras out of the player.
import { readFileSync, writeFileSync } from 'node:fs'
import { resolve } from 'node:path'
import { strict as assert } from 'node:assert'
import { tracks } from '../../tools/film/cut.mjs'

const [, , root, output] = process.argv
const read = file => JSON.parse(readFileSync(resolve(root, 'data/art/keys' + file + '.json')))
const cut = read('-tracks'), sheet = read(''), broadcast = read('-broadcast')
const at = ([east, north, up]) => 'glm::vec3{' + [east,up,-north].map(v=>'float('+v+')').join(',') + '}'
const lens = ({camera,target,lens}) =>
  'engine::camera::look(' + at(camera) + ',' + at(target) +
  ',{.focal=float(' + lens + '),.sensor=float(' + sheet.sensor * .75 + '),.frame=4.f/3})'
assert.equal(cut.end,sheet.end)
assert.equal(cut.black,sheet.black)
assert.equal(cut.fps,sheet.fps)
assert.deepEqual(cut.shots.map(s=>[s.name,s.first,s.last]),Object.entries(sheet.markers).map(([n,[a,b]])=>[n,a,b]))
writeFileSync(output,[
  '#pragma once',
  '#include <engine/render/camera-shots.hpp>',
  tracks('keys',cut),
  'namespace keys {',
  'inline const auto pod='+lens(broadcast.rocket)+', studio='+lens(broadcast.general)+';',
  'inline constexpr int stills[]{'+sheet.review+'},first[]{'+cut.shots.map(s=>s.first)+'};',
  'inline constexpr int end='+cut.end+', black='+cut.black+';',
  '}',
  ''
].join('\n'))
