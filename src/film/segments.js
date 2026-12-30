// The range plan uses the original MP4. Each group starts on a video keyframe.
// Positive runs contain pictures and negative runs contain AAC. Both tracks
// keep the times, edits and packet bytes checked by tools/film/fragments.py.
export const filmPath=keys=>keys?'./meanwhile-in-the-keys':'./bath-times-over'
const decode=text=>Uint8Array.from(atob(text),c=>c.charCodeAt(0))
const lengthOf=group=>group.runs.reduce((n,size)=>n+Math.abs(size),0)

export function fragment(group,payload) {
  const header=decode(group.header)
  if(payload.length!==lengthOf(group))throw Error('Incomplete movie group')
  const result=new Uint8Array(header.length+payload.length)
  result.set(header)
  let dst=header.length
  for(const video of [true,false]){
    let src=0
    for(const size of group.runs){
      const count=Math.abs(size)
      if((size>0)===video){
        result.set(payload.subarray(src,src+count),dst)
        dst+=count
      }
      src+=count
    }
  }
  return result
}

function event(target,name,signal,begin) {
  return new Promise((resolve,reject)=>{
    signal.throwIfAborted()
    function cleanup(){
      target.removeEventListener(name,done)
      target.removeEventListener('error',failed)
      signal.removeEventListener('abort',failed)
    }
    function done(){cleanup();resolve()}
    function failed(){cleanup();reject(signal.reason??Error('Movie buffer rejected'))}
    target.addEventListener(name,done)
    target.addEventListener('error',failed)
    signal.addEventListener('abort',failed)
    try{begin?.()}catch(e){cleanup();reject(e)}
  })
}

export async function loadMovie(movie,source,plan,signal,read=fetch) {
  const path=filmPath(plan.keys)
  const json=await read(path+'.mse.json',{signal})
  if(!json.ok)throw Error('Movie index unavailable')
  const index=await json.json()
  signal.throwIfAborted()
  if(index.sha256!==plan.sha256||!index.segments.length)throw Error('Movie index belongs to a different cut')
  const queue=source.addSourceBuffer(index.type)
  const append=bytes=>event(queue,'updateend',signal,()=>queue.appendBuffer(bytes))
  await append(decode(index.init))
  source.duration=index.duration
  let start=index.segments[0].offset
  for(const group of index.segments){
    const end=start+lengthOf(group)
    if(start!==group.offset||end>index.size||start>=end)throw Error('Invalid movie range')
    // Wait for play instead of reading the entire film at the autoplay prompt.
    while(queue.buffered.length&&queue.buffered.end(queue.buffered.length-1)>movie.currentTime+plan.ahead_s)
      await event(movie,'timeupdate',signal)
    if(movie.currentTime>plan.keep_s&&queue.buffered.length&&queue.buffered.start(0)<movie.currentTime-plan.keep_s)
      await event(queue,'updateend',signal,()=>queue.remove(0,movie.currentTime-plan.keep_s))
    const range=start+'-'+(end-1)
    const response=await read(path+'.mp4',{signal,headers:{Range:'bytes='+range}})
    if(response.status!==206||response.headers.get('Content-Range')!=='bytes '+range+'/'+index.size){
      await response.body?.cancel()
      throw Error('Movie range unavailable')
    }
    const payload=new Uint8Array(await response.arrayBuffer())
    signal.throwIfAborted()
    await append(fragment(group,payload))
    start=end
  }
  if(start!==index.size)throw Error('Unexpected last movie group')
  signal.throwIfAborted()
  source.endOfStream()
}

// WebKit can repeatedly load the rest of a long MP4 during normal playback.
// Use the standard desktop MediaSource API where both source types exist.
// Keep native playback on file players and browsers without this capability.
export function stream(movie,view,plan,failed) {
  if(!plan||!view?.ManagedMediaSource||!view.MediaSource||
     !['http:','https:'].includes(view.location.protocol))return null
  let source
  try{source=new view.MediaSource()}catch{return null}
  const url=view.URL.createObjectURL(source)
  const controller=new AbortController()
  const {signal}=controller
  source.addEventListener('sourceopen',()=>{
    loadMovie(movie,source,plan,signal).catch(error=>{
      if(!signal.aborted)failed(error)
    })
  },{once:true,signal})
  movie.src=url
  return ()=>{
    controller.abort()
    view.URL.revokeObjectURL(url)
  }
}
