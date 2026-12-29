// The host steps the game inside requestAnimationFrame. The document's
// animation clock stays fixed during that draw. End-of-draw wall time
// counts varying CPU work twice, once long and once short.
export function displayStamp(moving,timeline) {
  if(!moving)return undefined
  return timeline?.currentTime??performance.now()
}

// Use the starter's late-frame test on the moving scene. Reducing the pixel
// count does not replace the lighting pipeline in the middle of a line.
export function flightSize(config, tuner) {
  let last, level, meter, initial
  function reset() {
    last=undefined
    level=initial
    meter=tuner(initial)
  }
  function automatic(choice) {
    initial=choice.preset
    reset()
    return {preset:config.renderer,reason:config.reason}
  }
  function sample(now) {
    const previous=last
    last=now
    if(previous===undefined||now===undefined||!meter||meter.done)return false
    const change=meter.frame(now-previous)
    if(!change)return false
    level=change.preset
    return true
  }
  // Preserve the starter's pixel density on smaller screens. A capable
  // adapter can use the larger menu budget for text on the title screen.
  function profile(airborne, standard) {
    if(!initial)return standard[config.renderer]
    if(!airborne)return standard[initial==='high'?config.menu:initial]
    return {ratio:standard[config.renderer].ratio,pixels:config.pixels[level]}
  }
  return {automatic,profile,sample,reset}
}
