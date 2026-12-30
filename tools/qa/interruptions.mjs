import {statSync,readFileSync} from 'node:fs'
import {events} from './scenario.mjs'
import {checkMovieHold} from './briefing.mjs'
import {interval} from '../mac/range.cjs'

// A developer testing a Pages build may have only the LFS pointer locally.
// The Git LFS v1 pointer specification limits pointers to under 1024 bytes.
export function movieSize(path='film/out/bath-times-over.mp4') {
  const size=statSync(path,{throwIfNoEntry:false})?.size??0
  if(!size||size>=1024)return size
  const pointer=readFileSync(path,'utf8').match(/^version https:\/\/git-lfs\.github\.com\/spec\/v1\r?\noid sha256:[0-9a-f]{64}\r?\nsize (\d+)\s*$/)
  return pointer?Number(pointer[1]):size
}

// FilmScreen.stop removes src and calls load(). Chromium can then cancel
// the current read. A buffered showing may already have finished the read.
export function campaignEvents(page,bytes,base='capy://game/aerialcommandos/') {
  let movie=new URL('bath-times-over.mp4',base).href
  let playing,stopping,log,retry
  if(process.env.CAPY_TRACE_MOVIE==='1'){
    const ids=new WeakMap()
    const then=performance.now()
    let next=0
    function trace(event,request,details={}){
      if(request&&request.url()!==movie)return
      if(request&&!ids.has(request))ids.set(request,++next)
      const id=request=>ids.get(request)??null
      console.log('[movie]',JSON.stringify({ms:Math.round(performance.now()-then),event,
        request:id(request),playing:id(playing?.request),stopping:id(stopping?.request),...details}))
    }
    page.on('request',r=>{if(r.url()===movie)trace('request',r,{url:r.url(),method:r.method(),type:r.resourceType(),range:r.headers().range})})
    page.on('response',r=>{if(r.request().url()===movie)trace('response',r.request(),{status:r.status(),range:r.headers()['content-range']})})
    page.on('requestfinished',r=>trace('requestfinished',r))
    page.on('requestfailed',r=>{if(r.url()===movie)trace('requestfailed',r,{error:r.failure()?.errorText})})
    log=trace
  }
  // A quick skip can begin before headers arrive. The request itself
  // must predate input and the complete interval must match before abort.
  page.on('request',request=>{
    if(request.url()===movie&&request.method()==='GET'&&request.resourceType()==='media')
      playing={request}
  })
  page.on('response',response=>{
    if(response.request()!==playing?.request)return
    const range=playing.request.headers().range
    const part=interval(range,bytes)
    const content=response.headers()['content-range']
    if(part&&response.status()===206&&content==='bytes '+part.start+'-'+part.end+'/'+bytes){
      playing.range=range
      if(retry&&part.start===0)retry.range=range
    } else console.log('Unexpected movie response',response.status(),range,content)
  })
  page.on('requestfinished',request=>{if(playing?.request===request)playing=undefined})
  const errors=events(page,request=>{
    if(request!==playing?.request)return false
    playing=undefined
    if(request!==stopping?.request||!stopping.range||request.failure()?.errorText!=='net::ERR_ABORTED')return false
    stopping.cancelled=true
    return true
  })
  async function interrupt(reason,action) {
    // Snapshot the request identity before input. No exception for a new
    // request, a second failure or an abort outside this one teardown.
    stopping=playing
    log?.('start',stopping?.request,{reason,range:stopping?.range})
    try {
      await action()
      if(stopping?.cancelled)console.log('Cancelled movie read:',reason,stopping.range)
    }finally{
      log?.('return',stopping?.request,{reason,cancelled:!!stopping?.cancelled})
      stopping=undefined
    }
  }
  async function skipMovie(reason,action) {
    // Keep the detached badge to distinguish a completed hold from early
    // decoder recovery or a natural end.
    const badge=await page.locator('#film-skip').elementHandle()
    try {
      await interrupt(reason,async()=>{
        await action()
        const percent=await badge.evaluate(el=>{
          if(el.isConnected)throw Error('Skip badge is still attached')
          return Number(el.textContent.match(/(\d+)%$/)?.[1]??0)
        })
        log?.('badge',null,{reason,percent})
        checkMovieHold(percent)
        if(stopping&&stopping===playing)await finishRead(page,stopping.request)
      })
    }finally{await badge.dispose()}
  }
  // The Mac campaign forces exactly one decoder failure in a fresh document.
  // Require the recovery to open its own range, even on a warm replay.
  function expectRetry() {
    movie=new URL('bath-times-over.mp4?retry=1',base).href
    playing=undefined
    retry={url:movie}
    return retry
  }
  return {errors,interrupt,skipMovie,expectRetry}
}

// Keyup and the removal of the video can reach the page before Playwright
// delivers the final network event. Keep the original request identity until
// that event, bounded by the film player's timeout. The error filter above
// still rejects bad ranges, replacement requests and unexpected failures.
async function finishRead(page,request) {
  const {screen:{timeout_s}}=JSON.parse(readFileSync('data/cinema.json'))
  const {promise,resolve,reject}=Promise.withResolvers()
  const end=read=>{if(read===request)resolve()}
  page.on('requestfinished',end)
  page.on('requestfailed',end)
  const limit=setTimeout(()=>reject(new Error('Movie read is still pending after skip')),timeout_s*1000)
  try{await promise}
  finally{
    clearTimeout(limit)
    page.off('requestfinished',end)
    page.off('requestfailed',end)
  }
}
