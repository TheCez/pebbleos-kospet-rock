#!/usr/bin/env python3
"""Heart-rate accuracy from paired readings: lines `watch,reference` (BPM), optional header and
`#` comments; a watch value of 0 counts as "no reading". Prints MAE, bias, share within 5/10 BPM.
`mae.py --selftest` checks the arithmetic."""
import sys


def stats(pairs):
    got = [(w, r) for w, r in pairs if w > 0]
    if not got:
        return None
    err = [w - r for w, r in got]
    return {
        "n": len(pairs), "readings": len(got),
        "mae": sum(abs(e) for e in err) / len(err),
        "bias": sum(err) / len(err),
        "within5": sum(abs(e) <= 5 for e in err) / len(err),
        "within10": sum(abs(e) <= 10 for e in err) / len(err),
        "max": max(abs(e) for e in err),
    }


def load(path):
    pairs = []
    for line in open(path):
        line = line.split("#")[0].strip()
        if not line:
            continue
        try:
            w, r = (float(x) for x in line.split(",")[:2])
        except ValueError:
            continue  # header
        pairs.append((w, r))
    return pairs


if __name__ == "__main__":
    if sys.argv[1:] == ["--selftest"]:
        s = stats([(70, 72), (80, 75), (0, 90), (100, 112)])
        assert s["readings"] == 3 and abs(s["mae"] - (2 + 5 + 12) / 3) < 1e-9
        assert abs(s["bias"] - (-2 + 5 - 12) / 3) < 1e-9 and abs(s["within5"] - 2 / 3) < 1e-9
        print("mae.py selftest OK")
        sys.exit(0)
    s = stats(load(sys.argv[1]))
    if s is None:
        sys.exit("no readings")
    print(f"{s['readings']}/{s['n']} with a reading: MAE {s['mae']:.1f} BPM, bias {s['bias']:+.1f}, "
          f"within 5: {100*s['within5']:.0f}%, within 10: {100*s['within10']:.0f}%, worst {s['max']:.0f}")
