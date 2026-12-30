"""Find orders worth another listen in a full, real-time RECORD_ACT=1 flight.

The reference is the dry, shipped voice. A least squares fit at its best
sample offset estimates the voice in the recording. Everything else, including
lossy encoder and limiter error, counts toward the background. This is a
paired listening aid, not a loudness meter or a test of the voice actor.
"""
import argparse
import json
from pathlib import Path
import subprocess

import numpy as np
from scipy.signal import butter, correlate, sosfilt

ROOT = Path(__file__).resolve().parents[2]


def data(name):
    return json.loads((ROOT / "data" / (name + ".json")).read_text(encoding="utf-8"))


PLAN = data("measurement")["radio"]
HZ = PLAN["rate_hz"]
BAND = butter(PLAN["filter_order"], PLAN["band_hz"], btype="bandpass", fs=HZ, output="sos")


def decode(path, start=0, seconds=None):
    args = ["ffmpeg", "-nostdin", "-v", "error", "-threads", "1", "-ss", str(start), "-i", str(path)]
    if seconds:
        args += ["-t", str(seconds)]
    args += ["-vn", "-ac", "1", "-ar", str(HZ), "-f", "f32le", "-"]
    return np.frombuffer(subprocess.check_output(args), dtype="<f4").astype(np.float64)


def compare(reference, recording):
    if len(recording) < len(reference):
        raise ValueError("Recording ends before the order")
    voice = sosfilt(BAND, reference)
    mix = sosfilt(BAND, recording)
    frame = round(HZ * PLAN["frame_s"])
    length = len(voice) // frame * frame
    if not length or not np.any(voice):
        raise ValueError("Missing radio reference")
    powers = np.mean(voice[:length].reshape(-1, frame) ** 2, axis=1)
    gate = max(10 ** (PLAN["minimum_db"] / 10), powers.max() * 10 ** (-PLAN["active_range_db"] / 10))
    active = np.repeat(powers > gate, frame)
    if not active.any():
        raise ValueError("No active speech frames")
    alignment = correlate(mix, voice, mode="valid", method="fft")
    at = int(np.argmax(alignment))
    gain = alignment[at] / (voice @ voice)
    foreground = voice[:length][active] * gain
    rest = mix[at:at + length][active] - foreground
    lead = 20 * np.log10(np.linalg.norm(foreground) / max(np.linalg.norm(rest), np.finfo(float).eps))
    return at / HZ, float(lead)


def measure(folder, key):
    chapter = key.split(".")[0]
    report = json.loads((folder / (chapter + ".json")).read_text(encoding="utf-8"))
    cue = data("strings")[key]
    words = cue["speaker"] + ": " + cue["caption"]
    row = next((r for r in report["log"] if r["mark"].split("|")[6] == words), None)
    if not row or cue["file"] not in report["heard"]:
        raise ValueError("Missing order or caption for " + key)
    source = ROOT / "theaters" / cue["theater"] if cue.get("theater") else ROOT
    voice = decode(source / "sounds" / (cue["file"] + ".ogg"))
    # The clock stops for the briefing and reveal. Use ticks to find the
    # neighborhood and the actual recorded samples to locate the words.
    start = row["tick"] / data("flight/easy")["tick_hz"]
    mix = decode(folder / (chapter + "-mix.webm"), start, PLAN["search_s"] + len(voice) / HZ)
    offset, lead = compare(voice, mix)
    return start + offset, lead


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("recordings", type=Path, help="The act.mjs evidence folder")
    parser.add_argument("lines", nargs="*", help="Optional briefing or radio IDs from data/strings.json")
    args = parser.parse_args()
    for name in args.lines or PLAN["lines"]:
        position, db = measure(args.recordings, name)
        note = "  listen" if db < PLAN["listen_below_db"] else ""
        print(f"{name:20} {position:7.2f} s    {db:+5.1f} dB{note}")
