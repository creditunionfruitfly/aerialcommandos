import { existsSync, readFileSync } from 'node:fs'
import { extname, join, resolve } from 'node:path'
import { pathToFileURL } from 'node:url'

export const hosting = JSON.parse(readFileSync('data/hosting.json'))
export async function serve(port = 0, root = 'dist/web') {
  const { renderer } = JSON.parse(readFileSync('raysynapse.json'))
  const module = resolve('.raysynapse','renderer-'+renderer.revision.slice(0,12),'examples/starter/package.mjs')
  if (!existsSync(module) || !existsSync(join(root,'index.html'))) throw Error('Run ./dev package --web --pinned first')
  const { serveFolder } = await import(pathToFileURL(module))
  const server = await serveFolder(root, hosting.base.slice(1,-1), port)
  // Preserve the starter's range handling for streamed assets and seeking in the film.
  const types = {'.css':'text/css','.png':'image/png','.mp4':'video/mp4','.vtt':'text/vtt','.json':'application/json'}
  server.prependListener('request',(req,res) => {
    const extension = extname(req.url.split('?')[0])
    const mime = types[extension]
    // Pages serves the asset archive compressed. For uncompressed local
    // transfers use chunked delivery so the starter reads the response
    // directly instead of assembling a second, very large Blob in WebKit.
    const archive = extension === '.data' && req.method === 'GET' && !req.headers.range
    if (!mime && !archive) return
    const write = res.writeHead
    res.writeHead = function(status, headers) {
      if (archive && status === 200) delete headers['Content-Length']
      if (mime && (status === 200 || status === 206)) headers = {...headers, 'Content-Type':mime}
      return write.call(this,status,headers)
    }
  })
  const url = 'http://127.0.0.1:' + server.address().port + hosting.base
  return { server, url }
}

if (import.meta.main) {
  const target = process.argv[2]
  if (target && !/^M[0-9]+(?:-[a-z0-9-]+)?$/.test(target)) throw Error('Use a milestone such as M1')
  const root = target ? join('builds',target,'Capy Aerial Commandos.app','Contents','Resources','app','web') : 'dist/web'
  const { url } = await serve(Number(process.env.PORT ?? 8080),root)
  console.log('Play at ' + url)
}
