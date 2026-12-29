import { TIERS } from './support.js'
import { FilmScreen } from './video.js'
window.flightFilm = new FilmScreen(document)
const budget = @METAL_BUDGET@
const standard = Object.fromEntries(Object.entries(TIERS).map(([k,v])=>[k,v.pixels]))
const metal = navigator.platform?.startsWith('Mac')
// Keep Retina artwork in the menu and the engine's tuner and manual tiers intact.
// Reuse its canvas resize at the start of a frame, including window and screen changes.
function resolution(airborne,auto) {
  if (!metal) return
  const pixels = airborne && auto ? budget : standard
  for (const [name,cap] of Object.entries(pixels)) TIERS[name].pixels=cap
}
// The C++ menu controls the starter's existing resolution selector.
const deck = window.flightDeck = {
  phase: 'menu', locked: false, mission: false, asked: false,
  quality(value) {
    const tier = document.getElementById('tier')
    // The engine has to finish processing this input step before it can resize.
    if (!tier?.options.length) return
    queueMicrotask(() => {
      resolution(this.airborne, value===0)
      tier.value = ['auto','low','medium','high','high'][value] ?? 'auto'
      tier.dispatchEvent(new Event('change'))
    })
  },
  show(phase, mission, airborne) {
    this.airborne=airborne
    resolution(airborne, window.game?.resolution?.mode==='auto')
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
