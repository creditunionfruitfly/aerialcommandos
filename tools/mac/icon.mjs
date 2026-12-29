import { readFileSync,writeFileSync } from 'node:fs'
import { Resvg } from '@resvg/resvg-js'

// One transparent Blender portrait at every scale, including the 16-point Finder list.
const pilot = readFileSync('art/review/commando-icon.png').toString('base64')

export function icon(pixels) {
  const svg = `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024" width="1024" height="1024">
    <image href="data:image/png;base64,${pilot}" width="1024" height="1024"/>
  </svg>`
  return new Resvg(svg, { fitTo:{mode:'width',value:pixels} }).render().asPng()
}

if (import.meta.main) writeFileSync(process.argv[2],icon(Number(process.argv[3] || 512)))
