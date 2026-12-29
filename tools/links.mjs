import { existsSync, readFileSync } from 'node:fs'
import { posix } from 'node:path'
import MarkdownIt from 'markdown-it'
import GithubSlugger from 'github-slugger'

const md = new MarkdownIt({ html: true })
function page(file) {
  const tokens = md.parse(readFileSync(file, 'utf8'), {})
  const slugger = new GithubSlugger()
  const anchors = new Set(), links = []
  for (const [i, token] of tokens.entries()) {
    if (token.type === 'heading_open') {
      const title = tokens[i + 1].children.map(t => t.content).join('')
      anchors.add(slugger.slug(title))
    }
    for (const child of token.children ?? []) {
      const target = child.attrGet('href') ?? child.attrGet('src')
      if (target) links.push(target)
    }
    if (token.type === 'html_block' || token.type === 'inline') {
      for (const m of token.content.matchAll(/<(?:img|a)\s+[^>]*(?:href|src)="([^"]+)"/gi)) links.push(m[1])
      for (const m of token.content.matchAll(/<[^>]+\s(?:id|name)="([^"]+)"/gi)) anchors.add(m[1])
    }
  }
  return { anchors, links }
}

// The unmodified starter credits also refer to examples and the license in the renderer's tree.
async function checkRendererLink(path, revision) {
  const local = '.raysynapse/renderer-' + revision.slice(0, 12) + '/' + path
  if (existsSync(local)) return
  const url = 'https://raw.githubusercontent.com/creditunionfruitfly/raysynapse/' + revision + '/' + path
  const response = await fetch(url, { method: 'HEAD', signal: AbortSignal.timeout(20000) })
  if (!response.ok) throw Error('RAYSYNAPSE.md → ' + path + ' failed on the pinned renderer (' + response.status + ')')
}

export async function checkLinks(files, revision) {
  const pages = new Map(files.filter(f => f.endsWith('.md')).map(f => [f, page(f)]))
  const names = new Set(files)
  const inherited = new Set()
  for (const [from, { links }] of pages) {
    for (const link of links) {
      if (/^(?:[a-z][\w+.-]*:|\/\/)/i.test(link)) continue
      const [raw, fragment] = link.split('#')
      const relative = decodeURIComponent(raw.split('?')[0])
      const path = !relative ? from : relative.startsWith('/') ? posix.normalize(relative.slice(1)) :
        posix.join(posix.dirname(from), relative)
      const error = () => { throw Error('Broken relative link in ' + from + ' → ' + link) }
      if (path.startsWith('../')) error()
      if (!names.has(path) && !files.some(f => f.startsWith(path.replace(/\/$/, '') + '/'))) {
        if (from === 'RAYSYNAPSE.md' && (path === 'LICENSE' || path.startsWith('examples/'))) inherited.add(path)
        else error()
      }
      if (fragment && pages.has(path) && !pages.get(path).anchors.has(decodeURIComponent(fragment))) error()
    }
  }
  await Promise.all([...inherited].map(path => checkRendererLink(path, revision)))
}
