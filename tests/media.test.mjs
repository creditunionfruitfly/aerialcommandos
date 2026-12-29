import {test} from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {media,interval} from '../tools/mac/range.cjs'

test('The Mac player streams exactly the requested texture pages and film seeks', async()=>{
  const file='data/hosting.json'
  const data=readFileSync(file)
  const request=(range,method='GET')=>media(file,new Request('capy://game/aerialcommandos/test',{method,headers:range?{range}:{}}))
  for (const [range,start,end] of [['bytes=1-12',1,12],['bytes=21-',21,data.length-1],
    ['bytes=-13',data.length-13,data.length-1],['bytes=0-999999',0,data.length-1]]) {
    const response=await request(range)
    assert.equal(response.status,206)
    assert.equal(response.headers.get('Content-Range'),'bytes '+start+'-'+end+'/'+data.length)
    assert.deepEqual(Buffer.from(await response.arrayBuffer()), data.subarray(start,end+1))
  }
  for(const spec of ['bytes=-','bytes=8-3','bytes=0-1,4-8','bytes=-0','bytes=999999-','units=0-1']) {
    assert.equal(interval(spec,data.length),null)
    assert.equal((await request(spec)).status,416)
  }
  const response=await request('', 'HEAD')
  assert.equal(response.status,200)
  assert.equal(response.headers.get('Content-Length'),String(data.length))
  assert.equal(response.body,null)
  assert.deepEqual(Buffer.from(await (await request()).arrayBuffer()),data)
})
