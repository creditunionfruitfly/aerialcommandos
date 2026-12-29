'use strict'
const { app, BrowserWindow, dialog, Menu, protocol, net, session } = require('electron')
const { resolve, sep } = require('node:path')
const { pathToFileURL } = require('node:url')
const {media} = require('./range.cjs')
const root = resolve(__dirname, 'web')
const start = 'capy://game/aerialcommandos/'
protocol.registerSchemesAsPrivileged([{ scheme: 'capy', privileges: {
  standard: true, secure: true, stream: true, supportFetchAPI: true
} }])

async function resource(request) {
  const url = new URL(request.url)
  if (!['GET', 'HEAD'].includes(request.method) || url.host !== 'game' || !url.pathname.startsWith('/aerialcommandos/'))
    return new Response(null, { status: 403 })
  let relative
  try { relative = decodeURIComponent(url.pathname.slice('/aerialcommandos/'.length)) }
  catch { return new Response(null, { status: 400 }) }
  const path = resolve(root, relative || 'index.html')
  if (!path.startsWith(root + sep)) return new Response(null, { status: 403 })
  const file = /\.(pages|mp4|tile)$/.test(path) ? await media(path, request) :
    await net.fetch(pathToFileURL(path).href, { method: request.method, headers: request.headers })
  if (!file.ok) return file
  const types = { css:'text/css', png:'image/png', wasm: 'application/wasm', js: 'text/javascript', mjs: 'text/javascript', vtt: 'text/vtt',
    mp4: 'video/mp4', ogg: 'audio/ogg', html: 'text/html;charset=utf-8' }
  const headers = new Headers(file.headers)
  const mime = types[path.split('.').at(-1)]
  if (mime) headers.set('Content-Type', mime)
  headers.set('Content-Security-Policy', "default-src 'self' data: blob:; connect-src 'self' blob:; script-src 'self' 'unsafe-inline' 'wasm-unsafe-eval' blob:; style-src 'self' 'unsafe-inline'; object-src 'none'; base-uri 'none'")
  return new Response(file.body, { status: file.status, headers })
}

function openGame() {
  const win = new BrowserWindow({
    width: 1440, height: 900, minWidth: 800, minHeight: 520,
    title: app.name, backgroundColor: '#07182a', autoHideMenuBar: true,
    fullscreenable: true, webPreferences: {
      nodeIntegration: false, sandbox: true, contextIsolation: true, webSecurity: true,
      autoplayPolicy: 'no-user-gesture-required', spellcheck: false
    }
  })
  win.webContents.setWindowOpenHandler(() => ({ action: 'deny' }))
  win.webContents.on('will-navigate', (event, url) => { if (!url.startsWith(start)) event.preventDefault() })
  // Electron delegates a renderer's beforeunload warning to the app.
  win.webContents.on('will-prevent-unload', event => {
    const choice = dialog.showMessageBoxSync(win, {
      type: 'question', title: app.name, message: 'Leave the current flight?',
      detail: 'Progress since the last checkpoint may be lost.',
      buttons: ['Keep flying', 'Leave flight'], defaultId: 0, cancelId: 0
    })
    if (choice === 1) event.preventDefault()
  })
  win.loadURL(start)
}
if (!app.requestSingleInstanceLock()) app.quit()
else {
  app.on('second-instance', () => BrowserWindow.getAllWindows()[0]?.focus())
  app.whenReady().then(() => {
    protocol.handle('capy', resource)
    session.defaultSession.setPermissionRequestHandler((_contents, name, decide) => decide(name === 'fullscreen'))
    Menu.setApplicationMenu(Menu.buildFromTemplate([
      { label: app.name, submenu: [{role:'about'},{type:'separator'},{role:'hide'},{role:'hideOthers'},{role:'unhide'},{type:'separator'},{role:'quit'}] },
      { label: 'Window', submenu: [{role:'minimize'},{role:'zoom'},{role:'togglefullscreen'},{role:'close'}] }
    ]))
    openGame()
    app.on('activate', () => { if (BrowserWindow.getAllWindows().length === 0) openGame() })
  })
  app.on('window-all-closed', () => app.quit())
}
