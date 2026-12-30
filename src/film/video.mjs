import {filmPath, stream} from './segments.js'

// Neither feature is requested until the campaign or Extras asks for it.
// A decoder error returns control to the live briefing or Extras.
export class FilmScreen {
  constructor(dom, labels, plan, keysPlan) {
    this.keysPlan = keysPlan && {...keysPlan, keys: true}
    this.plan = plan
    this.dom = dom
    this.labels = labels
    this.failures = 0
    this.retry = ''
    this.state = 'idle'
  }
  play(gain, captions, keys = false, direct = false) {
    this.stop()
    if (keys && !this.keysPlan) throw Error('Keys feature not staged')
    const plan = direct ? null : keys ? this.keysPlan : this.plan
    const path = filmPath(keys)
    const name = this.labels[keys ? 'keys.title' : 'opening.title']
    const movie = this.dom.createElement('video')
    const track = this.dom.createElement('track')
    this.movie = movie
    this.state = 'loading'
    this.position = 0
    movie.autoplay = false
    movie.playsInline = true
    movie.preload = 'auto'
    movie.volume = Math.max(0, Math.min(1, gain))
    movie.muted = gain <= 0
    movie.controls = false
    movie.disablePictureInPicture = true
    movie.id = 'opening-film'
    movie.setAttribute('aria-label', name)
    track.kind = 'captions'
    track.srclang = 'en'
    track.label = 'English'
    track.default = captions
    track.src = path + '.en.vtt'
    movie.appendChild(track)
    const on = (kind, state) => {
      const set = event => {
        if (this.movie !== movie || this.state === 'error') return
        if (Number.isFinite(movie.currentTime)) this.position = movie.currentTime
        this.state = state
        // Chromium can reuse the local media buffer after a failed decoder.
        // Reopen the packaged bytes on the next selection only. The capy:
        // handler resolves the pathname, so this never changes the file.
        if (state === 'error' && event?.target !== track && this.dom.location?.protocol === 'capy:')
          this.retry = '?retry=' + ++this.failures
        this.dismiss?.()
      }
      movie.addEventListener(kind, set)
      return set
    }
    const fail = on('error', 'error')
    if (captions) track.addEventListener('error', fail)
    on('playing', 'playing')
    on('ended', 'ended')
    this.disconnect = stream(movie, this.dom.defaultView, plan, error => {
      if (this.movie !== movie) return
      console.warn('Movie stream:', error.message)
      // A static host without byte ranges can still play an ordinary MP4.
      // Never restart a scene the player has already watched.
      if ((this.state === 'loading' || this.state === 'blocked') && !movie.currentTime)
        this.play(gain, captions, keys, true)
      else fail()
    })
    if (!this.disconnect) movie.src = path + '.mp4' + this.retry
    this.retry = ''
    this.dom.body.appendChild(movie)
    if (track.track) track.track.mode = captions ? 'showing' : 'disabled'
    this.skip(0)
    this.start(movie, fail, name)
  }
  start(movie, fail, name) {
    const leader = this.dom.createElement('div')
    const title = this.dom.createElement('strong')
    const status = this.dom.createElement('p')
    const button = this.dom.createElement('button')
    leader.id = 'film-leader'
    title.textContent = name
    status.id = 'film-message'
    status.setAttribute('role', 'status')
    button.type = 'button'
    button.textContent = this.labels['opening.play']
    button.setAttribute('aria-describedby', status.id)
    leader.appendChild(title)
    leader.appendChild(status)
    leader.appendChild(button)
    this.dom.body.appendChild(leader)

    // Only a browser permission rejection needs a gesture. Retry this same
    // element inside the event itself, keeping the volume and caption track.
    const retry = () => {
      if (this.movie !== movie || this.state !== 'blocked') return
      this.dom.removeEventListener('keydown', key, {capture:true})
      attempt()
    }
    const key = event => {
      if (event.isComposing || event.ctrlKey || event.altKey || event.metaKey) return
      if (event.key !== 'Enter' && !(event.key === ' ' && event.target === button)) return
      event.preventDefault()
      event.stopPropagation()
      if (!event.repeat) retry()
    }
    this.dismiss = () => {
      this.dom.removeEventListener('keydown', key, {capture:true})
      leader.remove()
      this.dismiss = null
    }
    const rejected = error => {
      if (this.movie !== movie || this.state !== 'loading') return
      if (error?.name !== 'NotAllowedError') return fail()
      this.state = 'blocked'
      status.textContent = this.labels[movie.muted ? 'opening.muted' : 'opening.retry']
      button.hidden = false
      button.focus({preventScroll:true})
      this.dom.addEventListener('keydown', key, {capture:true})
    }
    const attempt = () => {
      this.state = 'loading'
      button.hidden = true
      status.textContent = this.labels['opening.loading']
      try { movie.play().catch(rejected) } catch (error) { rejected(error) }
    }
    button.addEventListener('click', retry)
    attempt()
  }
  time() {
    if (!this.movie || this.state === 'error') return -1
    if (this.state === 'ended') return -2
    if (this.state === 'blocked') return -3
    const t = this.movie.currentTime
    if (Number.isFinite(t)) this.position = t
    return this.position
  }
  skip(progress) {
    if (!this.movie) return
    if (!this.notch) {
      this.notch = this.dom.createElement('div')
      this.notch.id = 'film-skip'
      this.dom.body.appendChild(this.notch)
    }
    const label = progress > 0 ? 'Skip   ' + Math.ceil(Math.min(1, progress)*100) + '%' : 'Hold a key to skip'
    if (this.notch.textContent !== label) this.notch.textContent = label
  }
  stop() {
    const previous = this.movie
    this.movie = null
    this.dismiss?.()
    this.notch?.remove()
    this.notch = null
    this.state = 'idle'
    if (!previous) return
    this.disconnect?.()
    this.disconnect = null
    previous.pause()
    previous.removeAttribute('src')
    previous.load()
    previous.remove()
  }
}
