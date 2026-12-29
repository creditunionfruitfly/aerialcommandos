// Only the host module imports this adapter. Let the starter handle support,
// explicit choices, storage, the smoke player and the resolution controls.
export * from './support.js'
import {suggest as adapter} from './support.js'

export function suggest(device) {
  const choice=adapter(device)
  return window.flightDeck?.automatic(choice)??choice
}
