import { TIERS, tuner } from './support.js'
import { displayStamp, flightSize } from './flight-size.js'
import { FilmScreen } from './video.js'
window.flightFilm = new FilmScreen(document, @WEB_FILM@, @WEB_MOVIE_PLAN@, @WEB_KEYS_PLAN@)
const size = flightSize(@WEB_AUTO@, tuner)
const standard = Object.fromEntries(Object.entries(TIERS).map(([k,{pixels,ratio}])=>[k,{pixels,ratio}]))
// Set the budget before the host's next fit. Never resize the canvas here,
// as that clears the previously presented picture.
function resolution(airborne,setting=window.game?.resolution) {
  const auto=setting?.mode==='auto' && size.profile(airborne,standard)
  for (const [key,entry] of Object.entries(TIERS))
    Object.assign(entry,auto||standard[key])
}
// A manual MSAA change can replace the whole pipeline. Keep a copy of
// the menu while Graphics is open so no flight frame needs a copy.
const view = document.getElementById('view')
const held = document.createElement('canvas')
held.id = 'held-view'
held.hidden = true
view.after(held)
const picture = held.getContext('2d', {alpha:false})
let valid = false

// The C++ menu controls the starter's existing resolution selector.
const deck = window.flightDeck = {
  automatic: size.automatic,
  phase: 'menu', locked: false, mission: false, asked: false,
  hold() {
    resolution(this.airborne)
    if (valid) held.hidden = false
  },
  submitted(options) {
    const moving=this.airborne && !options && !document.hidden && !window.flightFilm.movie &&
      window.game?.resolution?.mode==='auto'
    if(size.sample(displayStamp(moving,document.timeline)))resolution(this.airborne)
    if (!held.hidden) held.hidden = true
    if (!picture || !options) {
      if (valid) held.width = held.height = 0
      valid = false
      return
    }
    if (held.width!==view.width) held.width=view.width
    if (held.height!==view.height) held.height=view.height
    picture.drawImage(view,0,0)
    valid = true
  },
  quality(value) {
    const tier = document.getElementById('tier')
    // The engine has to finish processing this input step before it can resize.
    if (!tier?.options.length) return
    queueMicrotask(() => {
      if(value===0)size.reset()
      resolution(this.airborne,null)
      tier.value = ['auto','low','medium','high','high'][value] ?? 'auto'
      tier.dispatchEvent(new Event('change'))
      resolution(this.airborne)
    })
  },
  show(phase, mission, airborne) {
    this.airborne=airborne
    resolution(airborne)
    this.phase = document.body.dataset.phase = phase
    this.mission = mission
    if (phase === 'menu' && document.pointerLockElement) document.exitPointerLock()
    if (phase === 'menu' || this.asked || location.protocol === 'capy:') return
    if (!navigator.userActivation?.isActive) return
    this.asked = true
    if (!document.fullscreenElement && document.fullscreenEnabled) {
      document.documentElement.requestFullscreen({keyboardLock:'browser'}).catch(() => { this.locked = false })
    }
  },
  capture() {
    const canvas = document.getElementById('view')
    canvas.toBlob(blob => {
      if (!blob) return
      const link = document.createElement('a')
      link.href = URL.createObjectURL(blob)
      link.download = 'Capy-' + Date.now() + '.png'
      link.click()
      setTimeout(() => URL.revokeObjectURL(link.href), 5000)
    },'image/png')
  }
}
document.addEventListener('fullscreenchange', async () => {
  deck.locked = false
  if (!document.fullscreenElement) {
    navigator.keyboard?.unlock?.()
    return
  }
  try {
    if (navigator.keyboard?.lock) await navigator.keyboard.lock(['KeyW','KeyT','ControlLeft','Space','Escape','Tab'])
    deck.locked = !!document.fullscreenElement
  } catch { deck.locked = false }
})
window.addEventListener('keydown', event => {
  if (deck.phase !== 'flight') return
  if (!deck.locked && location.protocol !== 'capy:' && event.code === 'ControlLeft')
    event.stopImmediatePropagation()
  if (event.code === 'Tab' || (event.ctrlKey && ['KeyW','KeyT','Space'].includes(event.code)))
    event.preventDefault()
},true)
window.addEventListener('beforeunload', event => {
  if (deck.mission && !document.fullscreenElement) {
    event.preventDefault()
    event.returnValue = true
  }
})
