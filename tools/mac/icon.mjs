import { readFileSync,writeFileSync } from 'node:fs'
import { Resvg } from '@resvg/resvg-js'

const badge = readFileSync('tools/mac/wing.svg','utf8')
const pilot = readFileSync('art/review/commando-icon.png').toString('base64')
const portrait = badge.slice(0,badge.indexOf('<path fill="#164967"')) + `
  <clipPath id="flight">
    <rect x="87" y="87" width="850" height="850" rx="190"/>
  </clipPath>
  <g clip-path="url(#flight)">
    <circle cx="551" cy="460" r="352" fill="url(#orange)" stroke="url(#rind)" stroke-width="12"/>
    <path fill="url(#metal)" opacity=".76" d="M-4 548L1100 260V292L0 566ZM-4 597L1100 331V352L0 609Z"/>
    <path fill="#6898ac" d="M0 803L1024 531V1024H0Z"/>
    <path fill="#173d58" d="M0 821L1024 549V1024H0Z"/>
    <image href="data:image/png;base64,${pilot}" width="1010" height="1010" x="65" y="21"/>
    <use href="#crest" transform="translate(505 516) scale(.48)"/>
  </g>
</svg>`

export function icon(pixels) {
  // The winged orange is readable even in a small Finder list.
  const svg = pixels < 64 ? badge : portrait
  return new Resvg(svg, { fitTo:{mode:'width',value:pixels} }).render().asPng()
}

if (import.meta.main) writeFileSync(process.argv[2],icon(Number(process.argv[3] || 512)))
