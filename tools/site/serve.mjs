import { existsSync, readFileSync } from 'node:fs'
import { resolve } from 'node:path'
import { pathToFileURL } from 'node:url'

export const hosting = JSON.parse(readFileSync('data/hosting.json'))
export async function serve(port = 0) {
  const { renderer } = JSON.parse(readFileSync('raysynapse.json'))
  const module = resolve('.raysynapse', 'renderer-' + renderer.revision.slice(0, 12), 'examples/starter/package.mjs')
  if (!existsSync(module) || !existsSync('dist/web/index.html')) throw Error('Run ./dev package --web --pinned first')
  const { serveFolder } = await import(pathToFileURL(module))
  const server = await serveFolder('dist/web', hosting.base.slice(1, -1), port)
  const url = 'http://127.0.0.1:' + server.address().port + hosting.base
  return { server, url }
}

if (import.meta.main) {
  const { url } = await serve(Number(process.env.PORT ?? 8080))
  console.log('Play at ' + url)
}
