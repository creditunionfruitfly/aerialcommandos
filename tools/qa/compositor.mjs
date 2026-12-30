// game.frames pauses during a resize. Read actual compositor output so a
// blank between the last old frame and the first new frame cannot hide.
import assert from 'node:assert/strict'
import {writeFileSync} from 'node:fs'
import {join} from 'node:path'

export async function watchDisplay(page,folder,label) {
  const cdp=await page.context().newCDPSession(page)
  const images=[]
  cdp.on('Page.screencastFrame',({sessionId,data})=>{
    images.push(data)
    void cdp.send('Page.screencastFrameAck',{sessionId}).catch(()=>{})
  })
  await cdp.send('Page.startScreencast',{format:'jpeg',maxWidth:320,maxHeight:180,everyNthFrame:1})
  return async ()=>{
    await cdp.send('Page.stopScreencast')
    await cdp.detach()
    const flat=await blankFrames(page,images,'image/jpeg')
    for(const i of flat)writeFileSync(join(folder,label+'-blank-'+i+'.jpg'),Buffer.from(images[i],'base64'))
    console.log(label,images.length,'compositor frames,',flat.length,'blank')
    assert.ok(images.length>1,'Waiting for compositor frames')
    assert.deepEqual(flat,[],'The display cleared during a preset change')
  }
}

// Test the actual compositor image. A healthy game snapshot can still
// coincide with an empty drawable during an output size change.
export function blankFrames(page,images,type) {
  return page.evaluate(async({frames,type})=>{
    const canvas=document.createElement('canvas')
    const ctx=canvas.getContext('2d',{willReadFrequently:true})
    const blank=[]
    for(const [i,bits] of frames.entries()) {
      const bytes=Uint8Array.from(atob(bits),c=>c.charCodeAt(0))
      const img=await createImageBitmap(new Blob([bytes],{type}))
      canvas.width=img.width
      canvas.height=img.height
      ctx.drawImage(img,0,0)
      img.close()
      const {data}=ctx.getImageData(0,0,canvas.width,canvas.height)
      if(data.every((v,j)=>v===data[j%4]))blank.push(i)
    }
    return blank
  },{frames:images,type})
}
