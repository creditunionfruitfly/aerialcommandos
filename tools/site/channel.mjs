import { readFileSync, writeFileSync } from 'node:fs'

const channel = process.argv[2]
if (!/^(latest|m\d+)$/.test(channel)) throw Error('Invalid save channel')
const file = 'raysynapse.json'
const settings = JSON.parse(readFileSync(file))
settings.id = 'aerialcommandos-' + channel
writeFileSync(file, JSON.stringify(settings, null, 2) + '\n')
