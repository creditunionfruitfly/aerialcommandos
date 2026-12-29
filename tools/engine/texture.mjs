// Use the pinned importer's PNG decoder. HUD art is always resident at its full resolution.
import { readFileSync, writeFileSync, mkdirSync } from 'node:fs'
import { dirname, join } from 'node:path'
import { pathToFileURL } from 'node:url'
import { strict as assert } from 'node:assert'
const [engine,source,output]=process.argv.slice(2)
const {decodePNG}=await import(pathToFileURL(join(engine,'engine/assets/textures.mjs')))
const {width,height,data}=decodePNG({getImage:()=>readFileSync(source),getMimeType:()=>'image/png'})
assert.equal(data.length,width*height*4)
assert.ok(Math.max(width,height)<=4096)
const prefix=Buffer.alloc(8)
prefix.writeUInt32LE(width,0)
prefix.writeUInt32LE(height,4)
mkdirSync(dirname(output),{recursive:true})
writeFileSync(output,Buffer.concat([prefix,data]))
