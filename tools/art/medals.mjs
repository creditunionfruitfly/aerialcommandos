// Original vector plates for the flight log. Regenerate with the same resvg
// installation as tools/mac/icon.mjs. The game and CI only need the PNG.
import { createRequire } from 'node:module'
import { readFileSync, writeFileSync } from 'node:fs'
import { resolve } from 'node:path'
const require = createRequire(new URL('../mac/package.json', import.meta.url))
const { Resvg } = require('@resvg/resvg-js')
const sheet = JSON.parse(readFileSync('data/art/livery.json'))
const ink='102138', paper='fff5d2', bright='fffef4', orange='ff7926', lemon='ffcf49'
const line = (c,w) => w ? ` stroke="#${c}" stroke-width="${w}"` : ''
const path = (d,c,s=ink,w=0) => `<path d="${d}" fill="${c?'#'+c:'none'}"${line(s,w)}/>`
const arc = (d,c,w) => path(d,null,c,w)
const circle = (x,y,r,c,s=ink,w=0) => `<circle cx="${x}" cy="${y}" r="${r}" fill="#${c}"${line(s,w)}/>`
const place = (x,y,content) => `<g transform="translate(${x} ${y})">${content}</g>`
const repeat = (n,fn) => Array.from({ length:n },(_,i)=>fn(i)).join('')
const mirror = mark => mark + `<g transform="translate(256 0) scale(-1 1)">${mark}</g>`

// Each colour crosses the wrap in its own layer. These are not copies of a
// uniform. The marks are ripples, feathers, cargo facets, ribbons and contours.
function lacquer (index,{camo:c}) {
  const layers = [
    [
      path('M-22 61Q8 13 65 21T154 8Q140 27 106 41T155 58Q123 72 89 62T20 79Q-21 101-22 61',c[1]),
      path('M72 59Q117 27 165 38T272 18Q247 54 218 58T203 78Q179 96 145 78T72 59',c[2]),
      path('M-51 155Q-12 97 44 97T136 85Q120 115 69 124T116 148Q67 145 17 162T-51 155',c[3]),
      path('M92 153Q111 113 165 118T258 88L235 108Q267 102 295 83L253 131Q225 158 179 141T92 153',c[1]),
      path('M165 213Q215 162 274 171L252 187Q276 189 312 154Q274 215 221 204T165 213',c[2]),
      path('M-14 254Q38 191 105 201T214 168Q195 215 150 220T118 240Q61 238 28 268Z',c[1]),
      path('M33 160Q62 132 110 165T189 165Q145 201 100 176T33 160M175 101Q147 109 129 96T175 101M32 41Q72 15 110 28Q58 27 32 41',c[4]),
      path('M43 232Q71 209 108 218Q70 228 65 237ZM125 130Q148 116 177 130Q142 128 125 130',c[3])
    ],[
      path('M27 -36Q54 66 164 106Q126 53 143 37Q103 37 27 -36',c[1]),
      path('M146 98Q164 45 217 15Q195 82 146 98M182 182Q217 130 292 126Q249 171 182 182',c[2]),
      path('M-25 78Q30 39 110 97Q51 72 30 103Q19 80-25 78M64 189Q144 103 229 81Q184 106 166 134Q125 129 64 189',c[4]),
      path('M47 217Q46 149 129 111Q112 162 47 217M183 179Q122 215 166 259Q155 204 183 179',c[1]),
      path('M106 178Q169 144 215 134Q175 154 162 174Q156 159 106 178M42 132Q60 137 106 105Q48 122 38 106Z',c[3]),
      path('M-49 252Q-10 180 40 170Q19 224-49 252M113 242Q103 219 144 192Q126 218 135 248Z',c[2]),
      path('M181 196Q162 232 213 273L204 247Q244 235 290 237L240 213Q200 223 181 196',c[3]),
      path('M175 56Q143 79 141 109Q160 100 194 77Q172 85 175 56M69 32Q98 72 138 85Q112 65 69 32',c[4])
    ],[
      path('M-39 51L60-19L128-11L95 22L122 41L72 39L43 65Z',c[2]),
      path('M73 102L150 12L210 15L200 48L285 1L208 113L178 94L132 131Z',c[1]),
      path('M-18 95L55 68L81 76L29 127L127 97L80 180L-43 145Z',c[3]),
      path('M83 194L173 96L224 139L189 165L150 156L166 210L107 246Z',c[2]),
      path('M207 164L269 97L279 137L253 150L304 179L223 214L173 206Z',c[1]),
      path('M-19 221L42 196L25 175L98 174L72 212L108 221L61 249L27 234Z',c[1]),
      path('M43 83L83 41L111 52L80 66ZM109 191L131 137L154 148ZM151 247L228 204L202 226Z',c[4]),
      path('M162 39L175 23L208 24L184 37ZM228 144L270 114L209 182Z',c[0])
    ],[
      path('M-49-23L72 12L121 62L194 105L51 69Z',c[1]),
      path('M108-9L200 2L307 127L164 40Z',c[3]),
      path('M32 92L107 104L194 181L264 224L96 163Z',c[2]),
      path('M-42 109L6 120L76 176L129 233L49 181Z',c[3]),
      path('M155 79L193 82L269 159L207 144Z',c[4]),
      path('M-12 183L65 218L77 239L46 234L98 288Z',c[1]),
      path('M94 166L183 215L194 199L273 245L175 237ZM75 51L164 115L92 86Z',c[4]),
      path('M145 63L216 114L177 97ZM200 34L233 38L241 82ZM46 99L131 141L97 104Z',c[1])
    ],[
      path('M13-18C88 50 154 5 143 79S123 142 78 109S-6 82 13-18',c[1]),
      path('M116 12C157-4 167-52 208-34S249 17 222 78S182 127 168 78S141 22 116 12',c[2]),
      path('M-29 91C27 35 89 57 79 103S72 141 27 163S-64 136-29 91',c[3]),
      path('M76 163C123 103 151 193 188 130S205 80 240 131S227 209 154 197S26 207 76 163',c[1]),
      path('M88 146C130 134 147 177 188 143S236 106 217 149S161 186 148 171S78 180 88 146',c[2]),
      path('M-29 219C26 181 59 159 90 226S53 272 15 227S-51 244-29 219M109 57C98 12 44 23 56 59S111 78 109 57',c[2]),
      path('M157 61Q170 154 201 98Q180 162 157 61M7 96Q50 60 59 101Q52 80 7 96M112 211Q180 188 182 213Q165 196 112 211',c[4]),
      path('M-26 147Q37 197 66 132Q33 181-26 147M126 203C178 179 208 255 158 242S87 221 126 203',c[3])
    ]
  ]
  return path('M0 0H256V256H0Z',c[0])+layers[index].map(mark =>
    repeat(9,i=>place((i%3-1)*256,(Math.floor(i/3)-1)*256,mark))).join('')
}

// Painted call sign, drawn as eight separate raised strokes without a font.
const letters = {
  C: 'M17 1H5L1 5V21L5 25H17',
  O: 'M5 1H13L17 5V21L13 25H5L1 21V5Z',
  M: 'M1 25V1L9 14L17 1V25',
  A: 'M0 25L7 1H11L18 25M3 17H15',
  N: 'M1 25V1L17 25V1',
  D: 'M1 1H11L17 7V19L11 25H1Z'
}
const sign = [...sheet.title].map((key,i)=>place(26*i,0,arc(letters[key],paper,5.1))).join('')

function badge (i,{field,shade,trim,light}) {
  const outlines = [
    'M7 42L31 30H84Q128 -20 172 30H225L249 42V76Q247 105 211 105H169L128 121L87 105H45Q9 105 7 76Z',
    'M10 30L74 36L128 9L182 36L246 30L235 69L248 88L188 103L128 120L68 103L8 88L21 69Z',
    'M9 50L31 26H93L111 11H145L163 26H225L247 50V91L209 92L193 107H158L128 120L98 107H63L47 92H9Z',
    'M7 31H89L128 10L167 31H249L234 50L246 82L197 99H157L128 120L99 99H59L10 82L22 50Z',
    'M5 68Q5 32 47 32H81L94 20Q128 -1 162 20L175 32H209Q251 32 251 68T209 104H168Q128 133 88 104H47Q5 104 5 68Z'
  ]
  const frame=outlines[i]
  let patch=path(frame,shade,paper,6.6)+path(frame,field,shade,3.8)
  patch+=mirror(path('M20 40L86 37L98 21L106 49H29Z',trim))
  patch+=mirror(path('M42 87H106L112 108L88 98L53 97Z',light))
  patch+=mirror(path('M62 31L118 26L112 43L82 41ZM75 23L118 25L115 28Z',paper,shade,2.1))
  patch+=path('M99 24Q128 66 157 24Z',orange,shade,4)+path('M101 24Q128 61 155 24Z',lemon,paper,1.8)
  patch+=arc('M110 35L128 24L123 43M133 43L128 24L146 35',paper,1.9)
  patch+=path('M21 46H242L234 86H13Z',shade,shade,3.8)
  patch+=arc('M24 45H240M16 87H233',light,1.8)
  patch+=`<g transform="translate(30 53) skewX(-8)">${sign}</g>`
  patch+=path('M96 92H160L149 104L128 112L107 104Z',shade)
  patch+=repeat(i+1,j=>place(128+(j-i/2)*8,99,path('M-3 4L-1 -4H3L1 4Z',trim)))
  return patch
}

function stripes ({shade,field,trim,light}) {
  const tail='M7 22L116 32L137 17Q185-11 218 24L246 49L229 78Q197 128 138 114L89 102L31 107L78 84L10 79L76 65L36 46L83 45Z'
  return path(tail,shade,paper,5)+path(tail,shade,shade,1.6)+
    path('M23 28L162 42L121 57ZM33 77L144 58L127 79ZM62 100L158 74L122 99Z',field)+
    path('M17 24L130 37L108 42ZM36 79L142 66L114 74Z',trim)+
    path('M67 96L138 78L126 88ZM54 49L119 52L88 58Z',light)
}
function wet (p) {
  return circle(164,60,47,p.field,p.light,3)+
    path('M92 49L124 58C106 21 154 6 177 27Q196 39 193 57Q207 58 215 68Q203 81 188 84Q175 107 135 105Q102 95 92 49Z',lemon,p.shade,5)+
    path('M102 61Q152 92 185 77Q139 123 102 61',orange)+
    path('M178 52Q199 56 222 47Q246 59 216 68Q201 83 179 70Z',orange,p.shade,4)+
    arc('M185 64Q201 71 223 64',p.shade,2.6)+
    arc('M130 33Q152 17 169 33',paper,5)+
    path('M128 40Q138 32 158 40L184 36L176 55Q169 65 156 52L150 48Q139 66 131 52Z',p.shade)+
    arc('M136 42L140 48M143 42L145 45M164 42L166 46',p.light,2)+
    path('M63 91Q99 65 134 90T222 84Q204 116 162 110T92 99Z',p.field,p.shade,2)+
    arc('M66 91Q95 74 128 91T219 85',paper,3.5)+
    circle(88,57,6,p.light,p.shade,2)+circle(100,36,4,paper)+circle(228,30,6,p.light,p.shade,2)
}
function swan (p) {
  return circle(163,58,47,p.trim,p.light,3)+
    path('M52 58Q103 62 167 108L106 100Z',p.light,p.shade,3)+
    path('M45 23L115 42Q135 50 147 77Q183 77 164 48C145 16 202 6 211 40L237 49L216 58L190 49Q185 48 195 68Q213 116 147 111Q98 110 62 64L102 76L54 46L94 56Z',paper,p.shade,4.7)+
    path('M94 87Q181 116 190 78Q185 107 157 105Q109 103 94 87M74 36Q138 52 133 73Q120 53 74 36',p.field)+
    path('M180 36L198 32L208 38L204 48L192 40Z',p.shade)+circle(193,37,2.5,paper)+
    path('M205 40L236 49L215 57L205 49Z',orange,p.shade,2)+
    path('M166 24L160 9L173 14L182 4L190 13L202 6L199 22Z',lemon,p.shade,2.6)+
    arc('M100 65L131 81M104 74L125 86',p.field,2.5)
}
function tide (p) {
  const segments=repeat(7,i=>`<g transform="rotate(${i*360/7})">${path('M-1 -7L-13 -32Q0 -39 13 -32L2 -7Z',orange)}</g>`)
  return circle(164,59,48,orange,p.shade,5)+circle(164,59,40,paper,lemon,5)+
    place(164,59,segments)+path('M176 19Q191 1 223 12Q213 31 176 19',p.light,p.shade,3)+
    path('M54 89Q101 41 141 75Q193 115 235 54Q231 103 176 113Q136 119 112 91Q94 75 54 89Z','167694',p.shade,4)+
    arc('M64 83Q100 54 134 75Q184 117 233 62',p.light,7)+
    path('M85 70C96 35 139 46 147 62Q122 47 121 67Q157 77 173 98Q122 90 115 79Q97 64 85 70',paper)+
    circle(80,57,5,paper,p.shade,2)+circle(63,62,3,p.light)+circle(222,39,4,paper)
}
function thread (p) {
  return circle(158,65,49,p.field,p.light,4)+
    arc('M133 101C188 137 215 34 150 23C119 19 105 58 132 64L218 39',lemon,9)+
    arc('M131 99C187 134 216 32 150 22',paper,2.4)+
    path('M58 81L112 65L130 56L146 26L161 22L157 50L204 39L237 39L210 55L167 68L188 90L168 93L135 75L108 80L90 95L81 95L86 80Z',paper,p.shade,4)+
    path('M113 74L199 48L212 48L181 59ZM154 71L179 88L167 89L141 74Z',p.trim)+
    path('M178 48L198 42L211 42L189 50Z',p.field)+
    arc('M114 48Q116 67 133 65',lemon,8)+
    path('M31 93L85 73L67 88Z',p.light)
}
function banana (p) {
  return circle(157,63,50,p.field,p.light,3)+
    arc('M117 52A41 41 0 0 1 191 39M121 48A34 34 0 0 1 183 41',p.light,2.5)+
    path('M143 61V34Q143 25 153 25H172V38H157V64Z',paper,p.shade,4)+
    path('M168 21L180 19V42L168 39Z',orange,p.shade,3)+
    path('M75 35L98 43L107 34L115 54Q144 85 207 54L224 41L219 72Q203 111 146 106Q104 95 91 61Z',lemon,p.shade,5)+
    path('M102 68Q155 113 215 63Q168 138 102 68',orange)+
    arc('M115 65Q148 84 175 72',paper,4)+
    path('M125 87L104 91L94 83L118 78Z',p.light,p.shade,2)+
    circle(192,68,6,p.shade)+circle(194,66,2,paper)+
    arc('M191 82Q201 84 207 74',p.shade,3.1)+
    circle(203,36,5,p.light,p.shade,2)+circle(228,27,7,paper,p.shade,3)+circle(239,15,3,p.light)
}

const noses=[wet,swan,tide,thread,banana]
const blocks=sheet.rewards.map((p,i)=>{
  const paint=`<g clip-path="url(#plate)">${lacquer(i,p)}</g>`
  return place(0,i*256,paint+place(256,0,stripes(p)+noses[i](p))+place(256,128,badge(i,p)))
}).join('')
const art=`<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink"
  width="${sheet.size*2}" height="${sheet.size*sheet.rewards.length}" viewBox="0 0 512 ${sheet.rewards.length*256}"
  stroke-linejoin="round" stroke-linecap="round"><defs><clipPath id="plate"><rect width="256" height="256"/></clipPath></defs>${blocks}</svg>`
const file=resolve(process.argv[2]??'art/jets/livery.png')
writeFileSync(file,new Resvg(art,{font:{loadSystemFonts:false}}).render().asPng())
writeFileSync(file+'.prov.yaml',`source: "Original five mission palettes, lettering and decals drawn in tools/art/medals.mjs from data/art/livery.json"
tool: "Hand-authored SVG with resvg 2.6.2"
date: "${sheet.date}"
license: original
role: character
`)
