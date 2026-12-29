import { strict as assert } from 'node:assert'
import { mkdtempSync, rmSync } from 'node:fs'
import { resolve, join } from 'node:path'
import { tmpdir } from 'node:os'
import { _electron } from 'playwright'
import { events,fly,testWindow } from '../qa/scenario.mjs'

const milestone=process.argv[2]??'M1'
const appName='Capy Aerial Commandos'
const executablePath=resolve('builds',milestone,appName+'.app/Contents/MacOS',appName)
const folder=process.env.EVIDENCE_DIR??resolve('builds',milestone,'observations')
const profile=mkdtempSync(join(tmpdir(),'capy-qa-'))
const app=await _electron.launch({executablePath,args:['--user-data-dir='+profile,'--mute-audio'],timeout:90000})
try {
  const page=await testWindow(app)
  const failures=events(page)
  const info=await app.evaluate(async ({app})=>{
    const gpu=await app.getGPUInfo('complete')
    return {chrome:process.versions.chrome,electron:process.versions.electron,
      device:gpu.gpuDevice?.find(x=>x.active)?.deviceString, gl:gpu.auxAttributes?.glRenderer,
      webgpu:app.getGPUFeatureStatus().webgpu}
  })
  console.log('Electron',info)
  assert.equal(await page.evaluate(()=>isSecureContext),true)
  await fly(page,folder,{menu:true,timing:true,landing:!!process.env.LAND,approachOnly:process.env.LAND==='only'})
  assert.deepEqual(failures,[])
} finally {
  await app.close()
  rmSync(profile,{recursive:true,force:true})
}
