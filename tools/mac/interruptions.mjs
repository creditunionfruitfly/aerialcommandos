import {events} from '../qa/scenario.mjs'
import {interval} from './range.cjs'

// FilmScreen.stop removes src and calls load(). Electron can then cancel
// the current read. A buffered showing may already have finished the read.
export function campaignEvents(page,bytes) {
  const movie='capy://game/aerialcommandos/bath-times-over.mp4'
  let playing,stopping
  page.on('response',response=>{
    if(response.url()!==movie)return
    const request=response.request()
    if(request.method()!=='GET'||request.resourceType()!=='media')return
    playing=undefined
    const range=request.headers().range
    const part=interval(range,bytes)
    const content=response.headers()['content-range']
    if(part&&response.status()===206&&content==='bytes '+part.start+'-'+part.end+'/'+bytes)
      playing={request,range}
    else console.log('Unexpected movie response',response.status(),range,content)
  })
  page.on('requestfinished',request=>{if(playing?.request===request)playing=undefined})
  const errors=events(page,request=>{
    if(request!==playing?.request)return false
    playing=undefined
    if(request!==stopping?.request||request.failure()?.errorText!=='net::ERR_ABORTED')return false
    stopping.cancelled=true
    return true
  })
  async function interrupt(reason,action) {
    // Snapshot the request identity before input. No exception for a new
    // request, a second failure or an abort outside this one teardown.
    stopping=playing
    try {
      await action()
      if(stopping?.cancelled)console.log('Cancelled movie read:',reason,stopping.range)
    }finally{stopping=undefined}
  }
  return {errors,interrupt}
}
