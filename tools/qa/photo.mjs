import { strict as assert } from 'node:assert'
import { readFileSync } from 'node:fs'

export function checkPhoto(moments,target) {
  const { studio,prior,steady,travel,resumed,filter,recount,raster,flying }=moments
  for(const s of [studio,prior,steady,travel,resumed,filter,recount,raster]) {
    assert.equal(s.mode,'photo')
    assert.equal(s.ticks,studio.ticks)
    assert.deepEqual(s.position,studio.position)
    assert.equal(s.samples,1)
  }
  assert.notDeepEqual(travel.photoEye,steady.photoEye)
  assert.equal(flying.mode,'easy')
  assert.ok(flying.ticks>studio.ticks)
  for(const s of [studio,raster,flying]) {
    assert.equal(s.pathTechnique,'Raster')
    assert.equal(s.pathRequested,false)
    assert.equal(s.pathDrawn,false)
    assert.equal(s.pathSamples,0)
  }
  if(!studio.pathPrepared) {
    for(const s of [prior,steady,travel,resumed,filter,recount]) {
      assert.match(s.pathReason,target==='web'?/^WebGPU/:/DXR 1\.1/)
      assert.equal(s.pathPreferred,studio.pathPreferred)
      assert.equal(s.pathDenoise,studio.pathDenoise)
      assert.equal(s.pathRequested,false)
      assert.equal(s.pathDrawn,false)
      assert.equal(s.pathSamples,0)
    }
    return
  }
  assert.equal(target,'windows')
  const profile=JSON.parse(readFileSync('data/presets.json')).profiles.find(p=>p.photo_bounces)
  for(const s of [prior,steady,resumed,recount]) {
    assert.ok(s.pathRequested&&s.pathDrawn,s.pathReason)
    assert.match(s.pathTechnique,/DXR 1\.1/)
    assert.equal(s.pathBounces,profile.photo_bounces)
    assert.ok(s.pathBytes>0)
  }
  assert.equal(steady.pathEpoch,prior.pathEpoch)
  assert.ok(steady.pathSamples>prior.pathSamples,'Stationary camera must accumulate')
  assert.ok(travel.pathSamples<steady.pathSamples,'A moving camera discards old light')
  assert.ok(resumed.pathSamples>travel.pathSamples)
  assert.notEqual(filter.pathDenoise,steady.pathDenoise)
  assert.ok(filter.pathSamples<resumed.pathSamples,'A filter change starts a fresh still')
  assert.ok(recount.pathSamples>filter.pathSamples)
}
