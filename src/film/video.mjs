// The only startup request for the movie is a new campaign or an Extras selection.
// A decoder error hands the playhead back to the matching in-engine cameras.
export class FilmScreen {
  constructor(dom) {
    this.dom = dom
    this.state = 'idle'
  }
  play(gain, captions) {
    this.stop()
    const movie = this.dom.createElement('video')
    const track = this.dom.createElement('track')
    this.movie = movie
    this.state = 'loading'
    this.position = 0
    movie.autoplay = false
    movie.playsInline = true
    movie.preload = 'auto'
    movie.volume = Math.max(0, Math.min(1, gain))
    movie.muted = !movie.volume
    movie.controls = false
    movie.disablePictureInPicture = true
    movie.id = 'opening-film'
    movie.setAttribute('aria-label', "Bath Time’s Over")
    track.kind = 'captions'
    track.srclang = 'en'
    track.label = 'English'
    track.default = captions
    track.src = './bath-times-over.en.vtt'
    movie.appendChild(track)
    const on = (kind, state) => {
      const set = () => {
        if (this.movie !== movie || this.state === 'error') return
        if (Number.isFinite(movie.currentTime)) this.position = movie.currentTime
        this.state = state
      }
      movie.addEventListener(kind, set)
      return set
    }
    const fail = on('error', 'error')
    if (captions) track.addEventListener('error', fail)
    on('playing', 'playing')
    on('ended', 'ended')
    movie.src = './bath-times-over.mp4'
    this.dom.body.appendChild(movie)
    if (track.track) track.track.mode = captions ? 'showing' : 'disabled'
    this.skip(0)
    try { movie.play().catch(fail) } catch { fail() }
  }
  time() {
    if (!this.movie || this.state === 'error') return -1
    if (this.state === 'ended') return -2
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
    this.notch?.remove()
    this.notch = null
    this.state = 'idle'
    if (!previous) return
    previous.pause()
    previous.removeAttribute('src')
    previous.load()
    previous.remove()
  }
}
