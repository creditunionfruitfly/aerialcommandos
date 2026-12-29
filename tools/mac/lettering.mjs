// Original cut letters. All artwork is generated at source resolution and shipped as a game texture.
import { Resvg } from '@resvg/resvg-js'
import { readFileSync, writeFileSync } from 'node:fs'

const brush = readFileSync('tools/mac/wing.svg','utf8').split('<defs>')[1].split('</defs>')[0]
const dash = {
 A:'M0 36L7 0H19L26 36H18L17 29H9L8 36ZM10 22H16L13 6Z',
 E:'M0 0H23V7H8V14H21V21H8V29H23V36H0Z',
 R:'M0 0H20L25 5V18L20 23L26 36H17L12 24H8V36H0ZM8 7V17H17V7Z',
 I:'M2 0H10V36H2Z',
 L:'M0 0H8V29H22V36H0Z',
 C:'M0 5L5 0H21L26 5V13H18V7H8V29H18V23H26V31L21 36H5L0 31Z',
 O:'M0 5L5 0H21L26 5V31L21 36H5L0 31ZM8 7V29H18V7Z',
 M:'M0 36V0H10L15 18L20 0H30V36H23V15L18 32H12L7 15V36Z',
 N:'M0 36V0H9L19 21V0H26V36H17L7 15V36Z',
 D:'M0 0H19L26 7V29L19 36H0ZM8 7V29H16L18 27V9L16 7Z',
 S:'M0 5L5 0H21L26 5V11H18V7H8V13L26 18V31L21 36H5L0 31V25H8V29H18V23L0 18Z'
}
let x=0
const subtitle=[...'AERIAL COMMANDOS'].map(letter=>{
  if(letter===' ') {x+=13;return ''}
  const position=x
  x+=({M:30,L:22,I:12,E:23}[letter]??26)+6
  return '<path transform="translate('+position+' 0)" d="'+dash[letter]+'"/>'
}).join('')
const art = `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 960 400" width="1920" height="800">
<defs>
${brush}
<linearGradient id="face" x1="0" y1="0" x2="0" y2="1">
<stop stop-color="#fffdea"/><stop offset=".435" stop-color="#fff6dc"/><stop offset=".445" stop-color="#8aa7b3"/><stop offset=".56" stop-color="#b4ccd2"/><stop offset="1" stop-color="#f9f4d9"/>
</linearGradient>
<linearGradient id="coat" x1="0" y1="0" x2=".13" y2="1"><stop stop-color="#fff69d"/><stop offset=".4" stop-color="#ffbd45"/><stop offset="1" stop-color="#f15a1b"/></linearGradient>
<path id="big" fill-rule="evenodd" d="
 M0 40L39 0H160L189 28V75H125V51H65V158H125V130H189V181L160 210H39L0 171Z
 M197 210L251 0H350L404 210H331L325 178H271L265 210Z M281 129H316L299 39Z
 M414 0H574L608 34V111L574 145H484V210H414Z M484 49V96H543V49Z
 M615 0H692L729 79L766 0H843L764 136V210H694V136Z"/>
<g id="name" fill-rule="evenodd">${subtitle}</g>
</defs>
<g transform="translate(70 39) skewX(-10)" stroke-linejoin="round">
 <use href="#big" transform="translate(0 15)" stroke="#061223" fill="#071729" stroke-width="32"/>
 <use href="#big" transform="translate(0 10)" stroke="#ee601e" fill="#eb661e" stroke-width="21"/>
 <use href="#big" stroke="#0c273d" fill="#0c273d" stroke-width="20"/>
 <use href="#big" fill="url(#face)" stroke="#fef5d8" stroke-width="5"/>
 <path fill="#49606b" d="M3 172L38 205H159L186 178V181L160 209H39L3 174ZM418 205H478L482 201V209H418ZM697 205H757L763 201V209H697Z"/>
 <path fill="#fffbe1" d="M2 42L40 1H159L167 9H42ZM252 1H349L351 8H258L242 44ZM415 1H574L581 8H426L415 24Z"/>
 <path fill="#0d2d43" d="M8 98L204 93L8 102ZM434 30L436 166L431 176Z" opacity=".51"/>
</g>
<g transform="translate(51 293) skewX(-10) scale(${849/(x-6)} 1.79)" stroke-linejoin="round">
 <use href="#name" transform="translate(0 3)" stroke="#041425" fill="#041425" stroke-width="8"/>
 <use href="#name" fill="url(#coat)" stroke="#ffce62" stroke-width=".68"/>
</g>
<path fill="#d0581b" d="M52 375H850L823 381H92ZM863 375H872L865 381H856Z"/>
<use href="#crest" transform="translate(325 -18) scale(.303)"/>
</svg>`
writeFileSync('art/ui/command.png',new Resvg(art).render().asPng())
writeFileSync('art/ui/crest.png',new Resvg('<svg xmlns="http://www.w3.org/2000/svg" width="480" height="360" viewBox="92 155 840 630"><defs>'+brush+'</defs><use href="#crest"/></svg>').render().asPng())
