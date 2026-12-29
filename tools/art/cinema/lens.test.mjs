import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import test from 'node:test'
import {expose} from './lens.mjs'

const source=name=>JSON.parse(readFileSync('data/art/'+name+'.json'))
const {cuts}=source('lenses')
const {markers}=source('opening')
const print=(r,g=r,b=r,blur=0)=>Buffer.from([r,g,b,blur,blur,blur])
const lens={light:[5,7,8,10],mask:[1],focus:.5,temporal:.5,limit:5,knee:180,slope:.5,saturation:1}
const frame=print(25,120,210,150)
const sample=(f,before,after,weight=1)=>[...expose(before,frame,after,f,[lens],[weight])]

test('Edges of the optical trim leave the original frame intact',()=>{
  for(const f of [4,5,10,11])assert.deepEqual(sample(f,print(255),print(0)),[25,120,210])
  assert.deepEqual(sample(7,print(255),print(0),0),[25,120,210])
  assert.deepEqual([...frame],[25,120,210,150,150,150])
})

test('Temporal correction is bounded in each channel before the highlight shoulder',()=>{
  assert.deepEqual(sample(7,print(255),print(255)),[93,140,183])
  assert.deepEqual(sample(7,print(0),print(0)),[83,130,175])
  assert.deepEqual(sample(6,print(0),print(0)),sample(7,print(0),print(0),.5))
  assert.deepEqual(sample(6,print(0),print(0)),[54,125,193])
})

test('A tracked window keeps its original texture while the lens travels with it',()=>{
  const pull={light:[6,7,7,8],mask:[1],amount:1}
  const run=f=>[...expose(print(0),frame,print(0),f,[{...lens,pull}])]
  assert.deepEqual(run(7),[25,120,210])
  assert.deepEqual(run(8),sample(8,print(0),print(0)))
})

test('The bus label keeps its own lettering on every bottle beat',()=>{
  const bottle=cuts.F05_Bus.zones.find(z=>z.bounds[1]>0)
  const shot=[{...bottle,mask:[1]}]
  const label=print(215,120,22)
  const sample=neighbor=>expose(print(neighbor),label,print(neighbor),bottle.light[1],shot)
  assert.deepEqual(sample(0),sample(255))
  assert.ok(sample(0)[0]<215)
  assert.deepEqual([...sample(0).subarray(1)],[120,22])
})

test('Final exposure moves in linear stops and holds the last level',()=>{
  const zone={...lens,light:[4,8,10,10],stops:[-2,-1,0]}
  const white=print(255)
  const value=f=>[...expose(print(0),white,print(5),f,[zone])]
  assert.deepEqual(value(4),[255,255,255])
  assert.deepEqual(value(6),[188,219,255])
  assert.deepEqual(value(8),[137,188,255])
  assert.deepEqual(value(10),value(8))
  assert.deepEqual([...expose(white,print(0),white,10,[zone])],[0,0,0])
})

test('Only approved camera frames and valid contact-print masks are graded',()=>{
  const [width,height]=source('screening').frame
  for(const [name,{zones,sigma}] of Object.entries(cuts)){
    const [first,last]=markers[name]
    assert.ok(sigma.length===2&&sigma.every(n=>n>0))
    for(const {light,feather,limit,bounds,focus,temporal,slope,saturation,pull,stops} of zones){
      const [left,top,right,bottom]=bounds
      assert.ok(0<=left&&left<right&&right<=width&&0<=top&&top<bottom&&bottom<=height)
      assert.ok(feather>=0&&limit>=0)
      if(stops){
        assert.ok(stops.length===3&&stops.every(Number.isFinite))
        assert.deepEqual([focus,temporal,limit,slope,saturation],[0,0,0,1,1])
      }
      if(pull) {
        assert.ok(pull.light[0]>=light[0]&&pull.light[3]<=light[3])
        assert.ok(pull.amount>=0&&pull.amount<=1&&pull.feather>=0)
      }
      assert.ok([focus,temporal,slope,saturation].every(n=>0<=n&&n<=1))
      assert.ok(light.length===4&&light[0]>=first&&light[3]<=last)
      assert.ok(light.every((n,i)=>Number.isInteger(n)&&(!i||n>=light[i-1])))
    }
  }
})
