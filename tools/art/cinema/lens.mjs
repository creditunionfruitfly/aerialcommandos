// A final display-referred trim for the graded Cycles frames. Only the
// current frame supplies texture. Neighbours may adjust its exposure by a
// bounded amount. Never mix cameras, move a silhouette or retime a frame.
import assert from 'node:assert/strict'
import {spawn,spawnSync} from 'node:child_process'
import {once} from 'node:events'
import {readFileSync, mkdirSync, existsSync, writeFileSync, renameSync} from 'node:fs'
import {createHash} from 'node:crypto'
import {join} from 'node:path'
import {parseArgs} from 'node:util'
import {Scan} from './scan.mjs'

const json=file=>JSON.parse(readFileSync('data/art/'+file+'.json'))
const {markers,fps,delivery}=json('opening')
const {luma,frame:contact,curve}=json('screening')
const {cuts}=json('lenses')
const file=frame=>String(frame).padStart(5,'0')+'.png'
const root='film/frames'
const folder=join(root,'finish',String(delivery[0]))
const digest=path=>createHash('sha256').update(readFileSync(path)).digest('hex')
const clamped=x=>Math.min(1,Math.max(0,x))
function ease(x) {
  const t=clamped(x)
  return t*t*(3-2*t)
}

function strength([a,b,c,d],f) {
  if(f<a||f>d)return 0
  if(f<b)return ease((f-a)/(b-a))
  if(f>c)return ease((d-f)/(d-c))
  return 1
}

// Feather the edges of each focus area in contact-sheet units. Sampling at
// pixel centres keeps lens placement fixed between proof and final.
function matte({bounds,feather},width,height) {
  const [x0,y0,x1,y1]=bounds
  const mask=new Float32Array(width*height)
  const [w,h]=contact
  for(let y=0;y<height;y++){
    const v=(y+.5)*h/height
    const dv=Math.max(0,v-y1,y0-v)
    for(let x=0;x<width;x++){
      const u=(x+.5)*w/width
      const du=Math.max(0,u-x1,x0-u)
      mask[y*width+x]=du||dv?(feather?ease(1-Math.hypot(du,dv)/feather):0):1
    }
  }
  return mask
}

// A moving mask keeps passenger windows in focus behind the branches.
// Sample it on the contact sheet and enlarge it bilinearly.
function readMask(name,cut,first,last,w,h) {
  const [cw,ch]=contact
  const {spread,gain}=cut.matte
  const total=cw*ch*(last+1-first)
  const res=spawnSync(process.env.FFMPEG_PATH||'ffmpeg',[
    '-v','error','-threads','1','-filter_threads','1','-start_number',String(first),'-start_number_range','1',
    '-i',join(root,'masks',name,'%05d.png'),'-vf','scale='+cw+':'+ch+':flags=area,format=gray,gblur=sigma='+spread,
    '-frames:v',String(last+1-first),'-threads','1','-f','rawvideo','pipe:1'],{maxBuffer:total+cw*ch})
  assert.equal(res.status,0,res.stderr.toString())
  assert.equal(res.stdout.length,total,'Incomplete focus masks for '+name)
  const data=res.stdout
  const weights=new Float32Array(w*h)
  return f=>{
    const start=(f-first)*cw*ch
    for(let y=0;y<h;y++){
      const v=Math.max(0,(y+.5)*ch/h-.5)
      const top=start+Math.floor(v)*cw,bottom=start+Math.min(ch-1,Math.floor(v)+1)*cw
      const t=v-Math.floor(v)
      for(let x=0;x<w;x++){
        const u=Math.max(0,(x+.5)*cw/w-.5)
        const i=Math.floor(u),j=Math.min(cw-1,i+1),s=u-i
        const upper=data[top+i]*(1-s)+data[top+j]*s
        const lower=data[bottom+i]*(1-s)+data[bottom+j]*s
        weights[y*w+x]=ease((upper*(1-t)+lower*t)*gain/255)
      }
    }
    return weights
  }
}

// A stop is a factor of two in linear light. Build the three short tables
// once per frame so the move through daylight keeps its original texture.
function exposure(stops,gain) {
  const [toe,slope,offset,exponent]=curve
  return stops.map(stop=>{
    const scale=2**(stop*gain)
    return Float32Array.from({length:256},(_,index)=>{
      const u=index/255
      const y=scale*(u<=toe?u/slope:((u+offset)/(1+offset))**exponent)
      return 255*(y<=toe/slope?y*slope:(1+offset)*y**(1/exponent)-offset)
    })
  })
}

export function expose(before,current,after,frame,lenses,foreground) {
  const size=current.length/2
  const out=Buffer.from(current.subarray(0,size))
  for(const {light,mask,focus,temporal,limit,knee,slope,saturation,pull,stops} of lenses) {
    const gain=strength(light,frame)
    if(!gain)continue
    const balance=stops?exposure(stops,gain):null
    // Allow one region to keep more of its light or detail through the move.
    const follow=pull?strength(pull.light,frame)*pull.amount:0
    for(let i=0,j=0;i<size;i+=3,j++) {
      const amount=(balance?1:gain)*mask[j]*(foreground?foreground[j]:1)*(follow?1-follow*pull.mask[j]:1)
      if(!amount)continue
      if(balance) {
        for(let channel=0;channel<3;channel++) {
          const v=out[i+channel]
          out[i+channel]=Math.min(255,Math.round(v+amount*(balance[channel][v]-v)))
        }
        continue
      }
      const y=luma[0]*out[i]+luma[1]*out[i+1]+luma[2]*out[i+2]
      for(let p=i;p<i+3;p++) {
        const center=out[p]
        const filtered=center+focus*(current[p+size]-center)
        const change=((before[p]+after[p])*.5-filtered)*temporal
        const light=filtered+Math.max(-limit,Math.min(limit,change))
        const rolled=light-Math.max(0,light-knee)*(1-slope)
        const tint=rolled+(1-saturation)*(y-center)
        out[p]=Math.round(Math.min(255,Math.max(0,center+amount*(tint-center))))
      }
    }
  }
  return out
}

const ffmpeg=(options,mode)=>spawn(process.env.FFMPEG_PATH||'ffmpeg',
  ['-v','error','-nostdin','-threads','1','-filter_threads','1','-filter_complex_threads','1',...options],
  {stdio:mode==='read'?['ignore','pipe','inherit']:['pipe','ignore','inherit']})

async function* read(proc,bytes) {
  let pair=Buffer.allocUnsafe(bytes),used=0
  for await(const chunk of proc.stdout) {
    let offset=0
    while(offset<chunk.length) {
      const added=chunk.copy(pair,used,offset)
      offset+=added
      used+=added
      if(used===bytes) {
        yield pair
        pair=Buffer.allocUnsafe(bytes)
        used=0
      }
    }
  }
  assert.equal(used,0,'Partial optical plate')
}

async function run(name,write,through) {
  assert.ok(Object.hasOwn(cuts,name),'Unknown optical pass')
  const cut=cuts[name]
  const [start,end]=markers[name]
  const first=Math.min(...cut.zones.map(z=>z.light[0]))
  const last=Math.max(...cut.zones.map(z=>z.light[3]))
  assert.ok(first>=start&&last<=end)
  const from=Math.max(start,first-fps)
  const to=Math.min(end,last+fps,through)
  assert.ok(to>=first)
  if(write)assert.ok(last<=to,'Cannot write a partial grade')
  const [w,h]=write?delivery:contact
  const [sx,sy]=cut.sigma.map((x,i)=>x*(i?h/contact[1]:w/contact[0]))
  const lenses=cut.zones.map(z=>({...z,mask:matte(z,w,h),
    pull:z.pull&&{...z.pull,mask:matte(z.pull,w,h)}}))
  const foreground=cut.matte?readMask(name,cut,first,last,w,h):null
  const orig=cut.motion?join(root,'shutter',name):join(root,'delivery')
  if(cut.motion)assert.ok(first===start&&last===end,'The shutter covers one entire camera')
  for(let f=first;f<=Math.min(to,last);f++)assert.ok(!existsSync(join(root,'before-lens',file(f))),
    'Restore the untouched delivery before regrading '+file(f))
  const filters='[0:v]scale='+w+':'+h+':flags=area,format=rgb24,split[image][input];'+
    '[input]format=gbrp,gblur=sigma='+sx+':sigmaV='+sy+',format=rgb24[soft];[image][soft]vstack'
  const source=ffmpeg(['-framerate',String(fps),'-start_number',String(from),'-start_number_range','1','-i',
    join(orig,'%05d.png'),'-filter_complex',filters,'-threads','1','-frames:v',String(to-from+1),
    '-f','rawvideo','-pix_fmt','rgb24','pipe:1'],'read')
  const finished=once(source,'close')
  const scan=write?null:new Scan(from)
  let dest,closed
  if(write) {
    mkdirSync(folder,{recursive:true})
    dest=ffmpeg(['-y','-f','rawvideo','-video_size',w+'x'+h,'-pixel_format','rgb24','-framerate',String(fps),
      '-i','pipe:0','-threads','1','-start_number',String(first),'-compression_level','4',join(folder,'%05d.png')],'write')
    closed=once(dest,'close')
  }
  let p,c,f=from
  async function processFrame(next) {
    const inside=f>=first&&f<=last
    const output=inside?expose(p??c,c,next??c,f,lenses,foreground?.(f)):c.subarray(0,w*h*3)
    if(scan)scan.push(output)
    if(dest&&inside&&!dest.stdin.write(output))await once(dest.stdin,'drain')
    if(write&&(f-first)%fps===0)console.log(name,f)
    f++
  }
  try {
    for await(const next of read(source,6*w*h)) {
      if(c)await processFrame(next)
      p=c; c=next
    }
    if(c)await processFrame()
    if(dest)dest.stdin.end()
    assert.equal((await finished)[0],0)
    if(dest)assert.equal((await closed)[0],0)
    assert.equal(f,to+1,'Incomplete source')
    if(write){
      const print=f=>digest(join(orig,file(f)))
      for(let i=first;i<=last;i++){
        const key=String(i).padStart(5,'0')
        const record={frame:i,camera:name,grade:cut,
          source:digest(join(root,'master',key+'.exr')),
          prints:[print(Math.max(start,i-1)),print(i),print(Math.min(end,i+1))],
          delivery:digest(join(folder,file(i)))}
        if(cut.matte)record.matte=digest(join(root,'masks',name,file(i)))
        const path=join(folder,key+'.json')
        writeFileSync(path+'.tmp',JSON.stringify(record)+'\n')
        renameSync(path+'.tmp',path)
      }
    }
  } finally {
    if(source.exitCode===null)source.kill()
    if(dest&&dest.exitCode===null)dest.kill()
  }
  if(scan){
    const result=scan.report()
    for(const key of ['general','red']){
      const r=result[key]
      console.log(name,from,to,key,r.issues.length,'flags',r.issues.slice(0,4),
        'peak area',r.peakConcurrentArea.toFixed(5),'zone',r.peakConcurrentZone.toFixed(5))
    }
    if(!result.ok)process.exitCode=1
  }
}

if(import.meta.main){
  const {values}=parseArgs({options:{cut:{type:'string'},write:{type:'boolean'},through:{type:'string'}}})
  for(const name of values.cut?[values.cut]:Object.keys(cuts))
    await run(name,values.write,Number(values.through??Infinity))
}
