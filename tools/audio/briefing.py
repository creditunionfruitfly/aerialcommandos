"""Measure the four licensed voice takes for silent playback and first mouth sample."""
import json
from pathlib import Path

import numpy as np
import soundfile as sf

root = Path(__file__).resolve().parents[2]
data = root / 'data'
lines = json.loads((data / 'strings.json').read_text())
record = {
    '_source': ('Measured from the four 48 kHz Sound by OpenAI performances in sounds/vo via '
                'tools/audio/briefing.py. One normalized mouth opening per animation frame. '
                'The 95th percentile and 0.63 power curve are animation design choices.'),
    'fps': json.loads((data / 'art/briefing.json').read_text())['fps'],
    'lines': {}
}
for take in range(1, 5):
    key = f'm01.brief.{take:02d}'
    wave, hz = sf.read(root / 'sounds' / (lines[key]['file']+'.ogg'))
    step = hz // record['fps']
    energy = np.array([np.sqrt(np.mean(wave[i:i+step]**2)) for i in range(0, len(wave), step)])
    normal = (energy / np.quantile(energy, .95)).clip(0,1)**.63
    record['lines'][key] = [round(float(v), 4) for v in normal]

(data / 'audio/briefing.json').write_text(json.dumps(record, indent=2)+'\n')
