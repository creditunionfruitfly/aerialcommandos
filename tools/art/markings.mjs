// Fit a removable layer to the exact exported triangles. Never project into a
// box around the aircraft. The canopy, pilot, stores and control surfaces move.
import { strict as assert } from 'node:assert'
import { readFileSync, writeFileSync } from 'node:fs'
import { deflateSync } from 'node:zlib'
import { decode } from './geometry.mjs'

const sheet=JSON.parse(readFileSync('data/art/livery.json'))
const repeat=JSON.parse(readFileSync('data/art/design.json')).Tangent.paint_repeat_m
const fit=sheet.fit
const aircraft=['tangent','pulp_wagon','zephyr_peel'] // sim::Jet order
const area=(a,b,c)=>Math.abs((b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]))/2

// Clip in paint space. Carry both surface position and normal through every cut.
function cut (vertices,axis,edge) {
  const inside=v=>edge?v[axis]<=1:v[axis]>=0
  const out=[]
  let a=vertices.at(-1)
  for(const b of vertices) {
    if(inside(a)!==inside(b)) {
      const t=(edge-a[axis])/(b[axis]-a[axis])
      out.push(a.map((v,k)=>v+t*(b[k]-v)))
    }
    if(inside(b))out.push(b)
    a=b
  }
  return out
}
function clip (points) {
  let poly=points
  for(const axis of [0,1])for(const edge of [0,1])poly=cut(poly,axis,edge)
  const faces=[]
  for(let i=2;i<poly.length;++i)
    if(area(poly[0],poly[i-1],poly[i])>1e-9)faces.push([poly[0],poly[i-1],poly[i]])
  return faces
}

function panels (g,bytes,index) {
  const node=g.nodes.find(n=>n.mesh===index && n.skin!==undefined)
  const names=g.skins[node.skin].joints.map(i=>g.nodes[i].name)
  const out=[]
  for(const part of g.meshes[index].primitives) {
    const { POSITION, NORMAL, TEXCOORD_0, JOINTS_0, WEIGHTS_0 }=part.attributes
    const points=decode(g,bytes,POSITION), normals=decode(g,bytes,NORMAL)
    const uv=decode(g,bytes,TEXCOORD_0), joints=decode(g,bytes,JOINTS_0)
    const weights=decode(g,bytes,WEIGHTS_0)
    const fixed=points.map((p,i)=>names[joints[i][0]]==='root' && weights[i][0]===1 &&
      Math.abs(uv[i][1]-(1+p[2]/repeat))<fit.uv_tolerance)
    const faces=decode(g,bytes,part.indices).flat()
    for(let i=0;i<faces.length;i+=3) {
      const tri=faces.slice(i,i+3)
      if(tri.every(j=>fixed[j]))
        out.push(tri.map(j=>({p:points[j],n:normals[j],u:uv[j][0]})))
    }
  }
  return out
}

function markings (name,parts,jet) {
  const cover=(where,project,accept)=>{
    const faces=parts.filter(t=>t.every(accept)).flatMap(t=>clip(t.map(project)))
    const coverage=faces.reduce((sum,t)=>sum+area(...t),0)
    assert.ok(Math.abs(coverage-1)<fit.uv_tolerance,name+' '+where+' UV coverage '+coverage)
    return faces
  }
  function cheeks ([center,width,arc,offset],letters) {
    return [-1,1].flatMap(side=>cover('cheek '+side+' '+center,({p:[x,y,z],n,u})=>[
      .5+(-z-center)*(letters?side:1)/width,
      .5+((u-(side>0?.5:1.5))*side-offset)/arc,
      x+fit.side_relief_m*side,y,z,...n
    ],({p,n})=>p[0]*side>0 && n[0]*side>0))
  }
  // The tip reads forward on both sides. The lettering reads left to right.
  const nose=cheeks(jet.nose,false)
  const badge=cheeks(fit.plate,true)
  const [right,forward,width]=jet.wing
  const wing=cover('upper wing',({p:[x,y,z],n})=>[
    .5+(x-right)/width,.5+2*(z+forward)/width,x,y+fit.wing_relief_m,z,...n
  ],({p,n,u})=>n[1]>.5 && p[0]>0 && Math.abs(u-p[0]/repeat)<fit.uv_tolerance)
  return [nose,[...badge,...wing]]
}

function surface (label,faces) {
  const ids=new Map(), vertices=[], indices=[], positions=[]
  for(const face of faces) {
    const tri=face.map(([u,v,x,y,z,nx,ny,nz])=>{
      const pack=(f,scale)=>Math.round(f*scale)
      const position=[x,y,z].map(f=>pack(f,1000))
      const uv=[u,v].map(f=>pack(f,65535))
      const normal=[nx,ny,nz].map(f=>pack(f,32767))
      const key=[...position,...normal,...uv].join(',')
      if(!ids.has(key)) {
        ids.set(key,vertices.length)
        vertices.push(`{{${position}},{${normal}},{${uv}}}`)
        positions.push(position)
      }
      return ids.get(key)
    })
    // A clip through a seam can leave a sliver narrower than a millimetre.
    // Exclude anything collinear after quantization, even if its UVs differ.
    const [p,q,r]=tri.map(i=>positions[i])
    const a=q.map((v,i)=>v-p[i]),b=r.map((v,i)=>v-p[i])
    if(a.some((v,i)=>v*b[(i+1)%3]!==b[i]*a[(i+1)%3]))indices.push(...tri)
  }
  assert.ok(indices.length>0 && vertices.length<65536)
  return `constexpr SurfacePoint ${label}Points[]{\n${vertices.join(',\n')}\n};\n`+
    `constexpr std::uint16_t ${label}Faces[]{${indices}};\n`+
    `constexpr Patch ${label}{${label}Points,${label}Faces};\n`
}

export function reviewLivery (buffer,name) {
  const jet=sheet.jets[name]
  const end=20+buffer.readUInt32LE(12)
  const g=JSON.parse(buffer.subarray(20,end))
  const index=g.meshes.findIndex(m=>m.name.endsWith('.Airframe'))
  assert.ok(index>=0)
  assert.equal(jet.paints.length,4)
  for(const [slot,paint] of jet.paints.entries()) {
    if(slot>=2 && !paint)continue
    const id=g.materials.findIndex(m=>m.name===paint)
    assert.ok(id>=0,name+' missing '+paint)
    if(slot<2)assert.ok(g.materials[id].pbrMetallicRoughness?.baseColorTexture,name+' stock paint '+paint)
    for(const [i,mesh] of g.meshes.entries())if(i!==index)
      assert.ok(mesh.primitives.every(p=>p.material!==id),name+' '+paint+' shared with '+mesh.name)
  }
  return markings(name,panels(g,buffer.subarray(end+8),index),jet)
}

function compile (source,destination) {
  const image=readFileSync(source)
  const n=sheet.size,w=image.readUInt32LE(),h=image.readUInt32LE(4)
  assert.equal(w,2*n)
  assert.equal(h,n*sheet.rewards.length)
  assert.equal(image.length,8+w*h*4)
  const header=['// Generated by tools/art/markings.mjs from the exported jets and medal artwork.']
  const airframes=[]
  for(const name of aircraft) {
    const jet=sheet.jets[name]
    const [nose,crest]=reviewLivery(readFileSync('models/'+name+'.glb'),name)
    header.push(surface(name+'Nose',nose),surface(name+'Crest',crest))
    airframes.push(`{{${jet.paints.map(p=>JSON.stringify(p))}}, {${name}Nose,${name}Crest},${jet.number_in_secondary?1:2}}`)
  }
  header.push(`constexpr PaintPlan plans[]{${airframes}};`)
  const layers=[]
  for(const [i,entry] of sheet.rewards.entries()) {
    let row=''
    for(const [j,[x,y,height]] of [[0,0,n],[n,0,n/2],[n,n/2,n/2]].entries()) {
      const bytes=Buffer.alloc(n*height*4)
      for(let k=0;k<height;++k) {
        const at=8+((i*n+y+k)*w+x)*4
        image.copy(bytes,k*n*4,at,at+n*4)
      }
      for(let y=0;y<height;++y)for(let x=0;x<n;++x) {
        const alpha=bytes[(y*n+x)*4+3]
        if(j===0)assert.equal(alpha,255,entry.id+' open paint')
        else if(!x||x===n-1||!y||y===height-1)assert.equal(alpha,0,entry.id+' decal bleed')
      }
      const packed=deflateSync(bytes,{level:9})
      const name='mission'+(i+1)+'layer'+j
      const lines=[]
      for(let start=0;start<packed.length;start+=64)lines.push(packed.subarray(start,start+64).join(','))
      header.push(`constexpr std::uint8_t ${name}[]{\n${lines.join(',\n')}\n};`)
      row+=`{${n},${height},${name}},`
    }
    layers.push(`{{${row}},0x${entry.trim},0x${entry.light},0x${entry.ink}}`)
  }
  header.push(`constexpr Finishes finishes[]{${layers}};`)
  writeFileSync(destination,header.join('\n')+'\n')
}
if(process.argv[1]?.endsWith('/markings.mjs') || process.argv[1]?.endsWith('\\markings.mjs'))
  compile(...process.argv.slice(2))
