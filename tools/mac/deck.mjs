// Original two-state flight deck artwork. From the repository root run
// pnpm --dir tools/mac install --frozen-lockfile, then node tools/mac/deck.mjs.
// No system fonts, online services or runtime rasterizer are needed.
import { Resvg } from '@resvg/resvg-js'
import { readFileSync, writeFileSync } from 'node:fs'
import assert from 'node:assert/strict'

const hud = JSON.parse(readFileSync('data/hud.json', 'utf8'))
const { ink, petrol, turquoise, ivory, coral, gold, pale, chrome, slate, density } = hud.deck_art
const w = hud.deck_width, resumeY = hud.deck_offline_y + hud.deck_locked
const h = resumeY + hud.deck_ribbon

// Cut each letter on a 40-unit cap line. The deep joins and open counters
// need to survive both an oblique cut and a reduction to 960 x 540.
const letters = {
  A: [29, 'M0 40L8 0H22L29 40H19L18 33H11L10 40ZM12 25H17L14.5 9Z'],
  B: [27, 'M0 40V0H19L26 5V16L22 20L27 24V35L21 40ZM10 8V16H16V8ZM10 24V32H17V24Z'],
  C: [26, 'M0 34V6L7 0H20L26 5V15L16 17V9H10V31H16V25L26 23V35L20 40H7Z'],
  D: [27, 'M0 40V0H19L27 7V33L19 40ZM10 9V31H15L17 29V11L15 9Z'],
  E: [23, 'M0 40V0H23L22 9H10V16H20V24H10V31H23L22 40Z'],
  F: [23, 'M0 40V0H23L22 9H10V17H20V26H10V40Z'],
  G: [27, 'M0 34V6L7 0H21L27 5V13L17 15V9H10V31H17V25H14V18H27V34L21 40H7Z'],
  H: [27, 'M0 40V0H10V15H17V0H27V40H17V25H10V40Z'],
  I: [10, 'M0 40V0H10V40Z'],
  L: [22, 'M0 40V0H10V31H22L21 40Z'],
  M: [35, 'M0 40V0H12L17.5 18L23 0H35V40H26V18L21 34H14L9 18V40Z'],
  N: [28, 'M0 40V0H10L19 20V0H28V40H18L9 20V40Z'],
  O: [27, 'M0 34V6L7 0H20L27 6V34L20 40H7ZM10 9V31H17V9Z'],
  P: [26, 'M0 40V0H20L26 6V21L20 27H10V40ZM10 9V18H16V9Z'],
  Q: [28, 'M0 34V6L7 0H20L27 6V32L24 35L28 40H18L17 38H5ZM10 9V30H14L12 26H17V9Z'],
  R: [28, 'M0 40V0H20L26 6V19L21 24L28 40H17L12 26H10V40ZM10 9V17H16V9Z'],
  S: [26, 'M0 35V27L10 25V32H16V25L0 19V6L6 0H20L26 5V12L16 14V8H10V14L26 20V34L20 40H6Z'],
  T: [26, 'M8 40V9H0L1 0H26L25 9H18V40Z'],
  U: [27, 'M0 34V0H10V31H17V0H27V34L20 40H7Z'],
  V: [28, 'M7 40L0 0H10L14 28L18 0H28L21 40Z'],
  X: [29, 'M0 40L8 19L1 0H12L15 12L18 0H28L21 19L29 40H18L14.5 27L11 40Z']
}

function label(text, x, y, height, width, color, tracking = 3.5) {
  let at = 0
  const paths = Array.from(text, letter => {
    if (letter === ' ') { at += 16; return '' }
    const [span, d] = letters[letter]
    const path = `<path transform="translate(${at})" d="${d}"/>`
    at += span + tracking
    return path
  })
  const sx = width / (at - tracking + 8)
  return `<g transform="translate(${x + 8 * sx} ${y - height / 2}) scale(${sx} ${height / 40}) skewX(-11)"
             fill="${color}" fill-rule="evenodd">${paths.join('')}</g>`
}

const icons = {
  // A rising flight of Tangents, a lone jet turning, and a range sight.
  campaign: `<path d="M30 1Q32 2 33 9L34 18L47 30V34L34 30L33 39L39 45V48L30 45L21 48V45L27 39L26 30L13 34V30L26 18L27 9Q28 2 30 1Z
                      M6 12L9 19L17 23V26L9 25L7 33L5 25L0 26V23L5 19Z
                      M54 12L55 19L60 23V26L55 25L53 33L51 25L43 26V23L51 19Z"/>`,
  free: `<path d="M58 2Q55 10 46 17L39 23L33 45L26 49L26 31L15 37L9 47L5 48L6 36L1 27L5 25L15 28L24 19L6 13L13 9L36 11L45 5Q53 0 58 2Z"/>
         <path d="M2 46L17 38L13 43ZM19 43L24 37L23 41L13 48Z"/>`,
  range: `<g stroke="currentColor" fill="none"><circle cx="30" cy="25" r="17" stroke-width="5"/>
          <path d="M30 0V14M30 36V50M5 25H19M41 25H55" stroke-width="5"/></g><circle cx="30" cy="25" r="5"/>`,
  options: `<path fill-rule="evenodd" d="M24 0H36L37 6L43 9L49 7L55 17L49 21V29L55 33L49 43L43 41L37 44L36 50H24L23 44L17 41L11 43L5 33L11 29V21L5 17L11 7L17 9L23 6ZM20 25A10 10 0 1 0 40 25A10 10 0 1 0 20 25"/>`,
  manual: `<path d="M2 8Q15 4 27 11V47Q14 40 2 44ZM33 11Q46 4 58 8V44Q46 40 33 47Z"/>
          <path d="M9 0Q17 -1 27 5L27 7Q18 2 9 3ZM33 5Q43 -1 51 0V3Q42 2 33 7Z"/>`,
  extras: `<path fill-rule="evenodd" d="M3 7H57V43H3ZM24 13V37L43 25Z M8 11H15V17H8ZM8 22H15V28H8ZM8 33H15V39H8Z M45 11H52V17H45ZM45 22H52V28H45ZM45 33H52V39H45Z"/>`,
  lock: `<path fill-rule="evenodd" d="M10 19H16V14A14 14 0 0 1 44 14V19H50V49H10ZM23 19H37V14A7 7 0 0 0 23 14ZM27 35V42H33V35A5 5 0 1 0 27 35Z"/>`
}
const icon = (name, x, y, height, color) =>
  `<g transform="translate(${x - height * .6} ${y - height / 2}) scale(${height / 50})" fill="${color}" color="${color}">${icons[name]}</g>`

const defs = `<defs>
  <linearGradient id="sun" x2=".12" y2="1"><stop stop-color="#FFE77A"/><stop offset=".62" stop-color="${gold}"/><stop offset="1" stop-color="#FF8D28"/></linearGradient>
  <linearGradient id="paper" x2=".12" y2="1"><stop stop-color="${pale}"/><stop offset=".7" stop-color="${ivory}"/><stop offset="1" stop-color="#D4E4DD"/></linearGradient>
  <linearGradient id="steel" x2=".4" y2="1"><stop stop-color="${petrol}"/><stop offset="1" stop-color="${ink}"/></linearGradient>
</defs>`

// A screen of dots fading toward the type, clipped inside the trailing edge.
function dots(x, y, color) {
  const marks = []
  for (let j = -4; j <= 4; j++) {
    for (let i = 0; i < 12; i++) {
      const dx = i * 5 + (j % 2) * 2.5
      marks.push(`<circle cx="${x - dx - 1.6 * Math.abs(j)}" cy="${y + 4 * j}" r="${1.45 - i * .11}"/>`)
    }
  }
  return `<g fill="${color}" opacity=".39">${marks.join('')}</g>`
}

// The large controls share one silhouette. The live choice extends both
// wings, lifts the nose and lights its two exhaust streaks.
function ribbon(title, name, width, selected, row, resume = false) {
  const front = selected ? 462 : 431, rear = selected ? 31 : 39
  const half = selected ? 27 : 23
  const hull = `M${rear + 17} ${-half}H${front - 7}L${front + 8} 0L${front - 20} ${half}H${rear}Z`
  const badge = `M${rear + 17} ${-half}H105L89 ${half}H${rear}Z`
  const paint = selected ? 'sun' : 'paper', line = selected ? coral : turquoise
  const typeH = selected ? 33 : 28
  const typeW = resume ? 174 : width * (selected ? 1.10 : 1)
  const size = selected ? 39 : 34
  const top = resume ? resumeY : row * hud.deck_ribbon
  return `<g transform="translate(${(selected ? w : 0) + (2 - row) * 5} ${top + hud.deck_ribbon / 2 - 2}) rotate(-1 250 0)" stroke-linejoin="round">
    <path d="${hull}" transform="translate(-2 3)" fill="${ink}" stroke="${ink}" stroke-width="11"/>
    <path d="${hull}" transform="translate(0 2)" fill="${line}" stroke="${line}" stroke-width="6"/>
    <path d="${hull}" fill="url(#${paint})" stroke="${selected ? ivory : ink}" stroke-width="5"/>
    <path d="${badge}" fill="url(#steel)"/>
    <path d="M106 ${-half}H111L95 ${half}H90Z" fill="${line}"/>
    <path d="M118 ${1-half}H${front-8}L${front-12} ${3-half}Z" fill="${pale}"/>
    <path d="M97 ${half}H${front-21}L107 ${half-4}Z" fill="${selected ? coral : chrome}"/>
    ${dots(front - 47, 0, selected ? coral : '#77A8AD')}
    <g transform="translate(${front} 0)">
      <path d="M-40 -${half}H-29L-13 0L-40 ${half}H-52L-26 0Z" fill="${selected ? coral : chrome}"/>
      <path d="M-23 -${half}H-8L7 0L-20 ${half}H-36L-9 0Z" fill="${selected ? ink : petrol}"/>
    </g>
    <g fill="${line}">
      <path d="M${rear-25} -17L${rear+9} -20L${rear+7} -14Z M${rear-18} 11L${rear+1} 9L${rear-1} 14Z"/>
      <path fill="${selected ? gold : ivory}" d="M${rear-28} -4L${rear+5} -8L${rear+3} 0Z"/>
    </g>
    ${icon(name, selected ? 68 : 72, 0, size, selected ? gold : ivory)}
    ${label(title, 121, 1.6, typeH, typeW, selected ? ivory : chrome)}
    ${label(title, 121, -.4, typeH, typeW, ink)}
    ${resume ? `<path fill="${ink}" d="M311 -14H389L380 14H302Z"/>${label('CONTINUE', 312, 0, 14, 67, ivory)}` : ''}
  </g>`
}

function tool(rect, title, name, width, selected) {
  const [x, y, span] = rect, right = span - 4
  const half = selected ? 24 : 22
  const frame = `M14 ${-half}H${right}L${right-10} ${half}H4Z`
  return `<g transform="translate(${x + (selected ? w : 0)} ${y + hud.deck_tool/2 - 1})" stroke-linejoin="round">
    <path d="${frame}" stroke="${ink}" stroke-width="6" transform="translate(0 2)"/>
    <path d="${frame}" stroke="${selected ? ivory : '#62AEB9'}" stroke-width="${selected ? 3 : 2}" fill="url(#${selected ? 'sun' : 'steel'})"/>
    <path d="M5 ${half-1}L${span-15} ${half-4}V${half-1}Z" fill="${selected ? coral : petrol}"/>
    ${icon(name, 26, 0, 21, selected ? ink : turquoise)}
    ${label(title, 41, 0, selected ? 20.5 : 19.5, width, selected ? ink : ivory, 4.5)}
  </g>`
}

function offline(x, width, title, textWidth, status = 'OFFLINE', statusWidth = 50) {
  return `<g transform="translate(${x} ${hud.deck_offline_y + hud.deck_locked/2})">
    <path d="M9 -17H${width}L${width-9} 17H0Z" fill="${ink}" fill-opacity=".8" stroke="${slate}" stroke-opacity=".46" stroke-width="1.5"/>
    ${icon('lock', 23, 0, 17, slate)}
    ${label(title, 41, 0, 15, textWidth, slate, 5)}
    ${label(status, width - statusWidth - 23, 0, 12, statusWidth, slate, 6)}
  </g>`
}

const plates = [false,true].map(focus => [
  ribbon('CAMPAIGN', 'campaign', 197, focus, 0),
  ribbon('CAMPAIGN', 'campaign', 197, focus, 0, true),
  ribbon('FREE FLIGHT', 'free', 219, focus, 1),
  ribbon('PRACTICE RANGE', 'range', 248, focus, 2),
  tool(hud.deck_options, 'OPTIONS', 'options', 78, focus),
  tool(hud.deck_manual, 'FLIGHT MANUAL', 'manual', 135, focus),
  tool(hud.deck_extras, 'EXTRAS', 'extras', 69, focus)
].join('')).join('')

const output = `<svg width="${w*2*density}" height="${h*density}" viewBox="0 0 ${w*2} ${h}" xmlns="http://www.w3.org/2000/svg">
  ${defs}${plates}
  ${offline(23, 244, 'SQUADRON OPS', 111)}
  ${offline(279, 192, 'VERSUS', 60)}
  ${offline(w + 52, 397, 'CAMPAIGN', 132, 'IN PREPARATION', 127)}
</svg>`
const image = new Resvg(output).render()
// A transparent texel on every edge keeps the linear filter from picking up
// a neighbour's ink. Run --check after editing the art or its source boxes.
const pixels = image.pixels
const clear = (x,y) => assert.equal(pixels[(y * image.width + x) * 4 + 3], 0, `Ink at ${x},${y}`)
for (const side of [0, w]) {
  const check = ([x,y,width],height) => {
    const l = (side+x)*density, r = l+width*density-1, t = y*density, b = t+height*density-1
    for (let i=l; i<=r; i++) { clear(i,t); clear(i,b) }
    for (let j=t; j<=b; j++) { clear(l,j); clear(r,j) }
  }
  for (const y of [0,hud.deck_ribbon,2*hud.deck_ribbon,resumeY]) check([0,y,w],hud.deck_ribbon)
  for (const box of [hud.deck_options,hud.deck_manual,hud.deck_extras]) check(box,hud.deck_tool)
  check([0,hud.deck_offline_y,w],hud.deck_locked)
}
const file = 'art/ui/deck.png'
if (process.argv.includes('--check')) assert.ok(image.asPng().equals(readFileSync(file)), 'Regenerate '+file)
else writeFileSync(file, image.asPng())
