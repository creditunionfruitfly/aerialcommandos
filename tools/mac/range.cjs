'use strict'
const {createReadStream} = require('node:fs')
const {stat} = require('node:fs/promises')
const {Readable} = require('node:stream')

// GPU texture pages and film seeks request a single byte interval. A full file
// response forces the streaming reader to cancel concurrent fetches.
function interval(spec, length) {
  const m = /^bytes=(\d*)-(\d*)$/i.exec(spec?.trim() ?? '')
  if (!m || (!m[1] && !m[2]) || length === 0) return null
  const start = m[1] ? Number(m[1]) : Math.max(0, length - Number(m[2]))
  const end = m[1] && m[2] ? Math.min(length - 1, Number(m[2])) : length - 1
  if (start >= length || end < start) return null
  return {start, end}
}

async function media(path, request) {
  let size
  try {
    const file = await stat(path)
    if (!file.isFile()) return new Response(null, {status:404})
    size = file.size
  } catch {
    return new Response(null, {status:404})
  }
  const headers = new Headers({'Accept-Ranges':'bytes'})
  const bytes = request.headers.get('range')
  const part = bytes ? interval(bytes, size) : null
  if (bytes && !part) {
    headers.set('Content-Range','bytes */'+size)
    return new Response(null, {status:416, headers})
  }
  if (part) headers.set('Content-Range','bytes '+part.start+'-'+part.end+'/'+size)
  headers.set('Content-Length',String(part ? part.end-part.start+1 : size))
  const body = request.method === 'HEAD' ? null : Readable.toWeb(createReadStream(path, part ?? {}))
  return new Response(body, {status:part ? 206 : 200, headers})
}

module.exports = {interval,media}
