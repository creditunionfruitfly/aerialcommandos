'use strict'
// The C++ panel controls the starter's existing resolution selector.
window.flightDeck = {
  phase: 'menu',
  quality(value) {
    const tier = document.getElementById('tier')
    if (tier?.options.length) {
      tier.value = ['auto','low','medium','high','high'][value] ?? 'auto'
      tier.dispatchEvent(new Event('change'))
    }
  },
  show(phase) {
    this.phase = document.body.dataset.phase = phase
    if (phase === 'menu' && document.pointerLockElement) document.exitPointerLock()
  }
}
