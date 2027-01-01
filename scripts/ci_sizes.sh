#!/bin/bash
# The sizes of a release build and the room left, as a Markdown table. The build already failed if something doesn't fit.
set -euo pipefail
. "$(dirname "$0")/env.sh"
python3 - "$P/build/releases/${1:-pt_crisp}" "${1:-pt_crisp}" <<'PY'
import io, json, sys, zipfile
z = zipfile.ZipFile(f"{sys.argv[1]}/rock_{sys.argv[2]}_update.zip"); i = json.loads(z.read("update.json"))
app = lambda n: (lambda y: y.read(json.loads(y.read("manifest.json"))["manifest"]["application"]["bin_file"]))(zipfile.ZipFile(io.BytesIO(z.read(n))))
pack = open(f"{sys.argv[1]}/rock_{sys.argv[2]}_resources.pbpack", "rb").read()
rows = [("Firmware, internal flash", len(app("firmware.zip")), 0xF5000 - 0x26000), ("Assets, external flash", len(pack), 0xC0000),
        ("Packed copy for quick switching", len(app("store.zip")), 0xB0000)]
print("| Part | Bytes | Limit | Free |\n| --- | ---: | ---: | ---: |")
for n, a, b in rows: print(f"| {n} | {a} | {b} | {b - a} |")
if any(a > b for _, a, b in rows): sys.exit("too large")
PY
