import {readFileSync,writeFileSync} from 'node:fs'
import {Resvg} from '@resvg/resvg-js'

const pilot=readFileSync('art/review/commando-icon.png').toString('base64')

// One dark instrument face behind the Blender portrait at every Finder size.
const dial=Array.from({length:60},(_,i)=>{
  const major=i%5===0
  return '<path transform="rotate('+i*6+' 512 512)" d="M512 110v'+(major?39:16)+'" stroke-width="'+(major?7:4)+'"/>'
}).join('')

export function icon(pixels) {
  const svg=`<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024" width="1024" height="1024">
    <defs>
      <linearGradient id="bezel" x1=".12" y1="0" x2=".85" y2="1">
        <stop stop-color="#a2becc"/><stop offset=".3" stop-color="#314959"/>
        <stop offset=".8" stop-color="#071320"/><stop offset="1" stop-color="#345063"/>
      </linearGradient>
      <radialGradient id="night" cx=".38" cy=".31" r=".76">
        <stop stop-color="#375f79"/><stop offset=".61" stop-color="#0c2439"/><stop offset="1" stop-color="#030b16"/>
      </radialGradient>
      <rect id="plate" x="49" y="49" width="926" height="926" rx="204"/>
      <clipPath id="mask"><use href="#plate"/></clipPath>
    </defs>
    <use href="#plate" fill="url(#night)" stroke="url(#bezel)" stroke-width="14"/>
    <g clip-path="url(#mask)">
      <g fill="none" stroke="#a7d5eb" opacity=".28">
        <circle cx="512" cy="512" r="413" stroke-width="3"/>
        ${dial}
      </g>
      <image href="data:image/png;base64,${pilot}" x="43" y="28" width="968" height="968"/>
    </g>
  </svg>`
  return new Resvg(svg,{fitTo:{mode:'width',value:pixels}}).render().asPng()
}

if(import.meta.main)writeFileSync(process.argv[2],icon(Number(process.argv[3]||512)))
