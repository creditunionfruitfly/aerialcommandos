import { mkdirSync, readFileSync, writeFileSync } from 'node:fs'
import { join } from 'node:path'
import { Resvg } from '@resvg/resvg-js'
import sizes from '../../data/art/icon.json' with { type: 'json' }

const source = readFileSync(new URL('../../art/ui/tangent.svg', import.meta.url), 'utf8')
const favicon = new URL('../../art/ui/app-icon.png', import.meta.url)

export function icon(pixels) {
  if (!Number.isSafeInteger(pixels) || pixels < 1) throw RangeError('Expected a positive icon width in pixels')
  // The SVG opens on its full illustration. Select a new drawing before
  // rasterising so even the 16 px Finder entry has a distinct silhouette.
  const layer = sizes.cuts.find(cut => pixels <= cut.through)?.layer ?? 'display'
  if (!source.includes('id="' + layer + '"')) throw Error('Missing icon drawing ' + layer)
  const svg = source.replace('href="#display"', 'href="#' + layer + '"')
  return new Resvg(svg, { fitTo: { mode: 'width', value: pixels }, font: { loadSystemFonts: false } }).render().asPng()
}

export function writeIconset(directory) {
  mkdirSync(directory)
  for (const size of sizes.points) for (const scale of sizes.scales) {
    const suffix = scale === 1 ? '' : '@' + scale + 'x'
    const file = 'icon_' + size + 'x' + size + suffix + '.png'
    writeFileSync(join(directory, file), icon(size * scale))
  }
}

if (import.meta.main) {
  if (process.argv[2] === '--favicon') writeFileSync(favicon, icon(sizes.faviconPixels))
  else writeFileSync(process.argv[2], icon(Number(process.argv[3] ?? sizes.points.at(-1))))
}
