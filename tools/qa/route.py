"""Check a RaySynapse frames.csv against the Florida route and the README budgets."""
import argparse
import csv
import json
import math
from pathlib import Path
from statistics import median

ROOT = Path(__file__).resolve().parents[2]


def timings(series):
    if not series:
        return {"samples": 0}
    series = sorted(series)
    return {"samples": len(series), "median": median(series),
            "p95": series[math.ceil(len(series) * .95) - 1],
            "p99": series[math.ceil(len(series) * .99) - 1], "max": series[-1]}


def number(row, key, integer=False):
    value = float(row[key])
    if not math.isfinite(value) or value < 0 or (integer and not value.is_integer()):
        raise ValueError(f"Invalid {key} on frame {row['frame']}")
    return int(value) if integer else value


def analyze(rows, limits, keys, web=True):
    warm = limits["warmup_frames"]
    if len(rows) <= warm or warm < 1:
        raise ValueError("No timed frames after warm-up")
    counted = rows[warm:]
    issues = []
    wall = [number(row, "ms") for row in counted]
    cpu = [number(row, "cpu_ms") for row in counted]
    gpu = timings([number(row, "gpu_ms") for row in counted if row["gpu_ms"]])
    typical = median(wall)
    if not typical:
        raise ValueError("Missing frame duration")
    # Readbacks finish on a later draw. An internal hole or a longer tail
    # than the timer ring can hold is missing evidence, even with a good p95.
    pending = next((i for i, row in enumerate(reversed(counted)) if row["gpu_ms"]), len(counted))
    gpu["pending_at_end"] = pending
    slots = limits["pending_gpu_slots"]["web" if web else "windows"]
    if not gpu["samples"] or pending > slots or gpu["samples"] + pending != len(counted):
        issues.append("Incomplete GPU timing")
    if gpu["samples"] and (gpu["p95"] > limits["gpu_p95_ms"] or gpu["p99"] > limits["gpu_p99_ms"]):
        issues.append("GPU frame budget exceeded")
    heap = max(number(row, "Wasm bytes", True) for row in counted) if web else None
    if web and (not heap or heap >= limits["wasm_limit_bytes"]):
        issues.append("WebAssembly heap missing or above budget")
    misses = max((number(row, "Tile misses", True) for row in counted if row.get("Tile misses")), default=0)
    if misses:
        issues.append("Unresolved terrain requests")
    arrivals = []
    previous = rows[warm - 1]
    for i, row in enumerate(counted):
        frame = number(row, "frame", True)
        if frame != number(previous, "frame", True) + 1:
            raise ValueError(f"Frame gap at {frame}")
        step = number(row, "Tile revision", True) - number(previous, "Tile revision", True)
        key = number(row, "Tile number", True)
        if not 1 <= key <= len(keys) or step not in (0, 1):
            raise ValueError(f"Unknown or skipped tile on frame {frame}")
        if not step and key != number(previous, "Tile number", True):
            raise ValueError(f"Tile changed without a new revision at {frame}")
        if step:
            end = min(len(counted), i + limits["arrival_context_frames"] + 1)
            ratio = wall[i] / typical
            first = number(previous, "Ground revision", True)
            edits = [j - i for j in range(i, end) if number(counted[j], "Ground revision", True) != first]
            arrivals.append({"tile": keys[key - 1], "frame": frame, "ms": wall[i],
                             "ratio": round(ratio, 3), "context_max_ms": max(wall[i:end]),
                             "first_ground_change_after": edits[0] if edits else None})
            if ratio > limits["arrival_max_median_ratio"]:
                issues.append(f"Tile arrival exceeded budget at frame {frame}")
        previous = row
    if not arrivals:
        issues.append("No new grids after warm-up")
    return {"ok": not issues, "issues": issues, "warmup": warm, "wall_ms": timings(wall),
            "cpu_ms": timings(cpu), "gpu_ms": gpu, "wasm_bytes": heap, "misses": misses,
            "arrivals": arrivals}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("table", type=Path)
    parser.add_argument("--windows", action="store_true", help="Check a native run without a WebAssembly heap")
    args = parser.parse_args()
    limits = json.loads((ROOT / "data/measurement.json").read_text())
    manifest = json.loads((ROOT / "theaters/florida/manifest.json").read_text())
    with args.table.open(newline="", encoding="utf-8-sig") as table:
        report = analyze(list(csv.DictReader(table)), limits, [tile["id"] for tile in manifest["tiles"]],
                         not args.windows)
    print(json.dumps(report, indent=2))
    return 0 if report["ok"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
