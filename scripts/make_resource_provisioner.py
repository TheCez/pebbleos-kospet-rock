#!/usr/bin/env python3
"""Generate an Espruino Web IDE script (send to RAM) that writes the PebbleOS system resource pack
into the Kospet Rock's external SPI flash at system-resources-bank-0 (chip offset 0x200000; Espruino
maps the chip at 0x60000000).

BLE upload drops characters when the watch's input FIFO overflows during flash writes, so the script
is idempotent per 4 KB page: P(i,crc) skips a page whose CRC already matches, otherwise erases it;
w() writes only into the page P just opened. A final pass prints VERIFY OK or the bad pages; sending
the same script again repairs only those pages.

It overwrites whatever Espruino Storage kept there: back up first.
Also writes check_resources_espruino.js next to <out.js>: a short script that prints the bad pages.
--only 0,129,... writes a repair script for just those pages (a long upload can fail at its end).
Usage: make_resource_provisioner.py <system_resources.pbpack> <out.js> [--only i,j,...]"""
import base64, os, sys, zlib

BANK = 0x60200000
PAGE = 4096
CHUNK = 512

pack = open(sys.argv[1], "rb").read()
size = len(pack)
pack += b"\xff" * (-len(pack) % PAGE)
pages = len(pack) // PAGE
crcs = [zlib.crc32(pack[o:o + PAGE]) for o in range(0, len(pack), PAGE)]
only = None
if len(sys.argv) > 4 and sys.argv[3] == "--only":
    only = sorted({int(x) for x in sys.argv[4].split(",") if x != ""})
todo = only if only is not None else list(range(pages))

# One line that only defines the check and starts it on a timer: the IDE's upload ends at once,
# and the checksums run afterwards, 8 pages per step. Checking inside the upload (one line per 16
# pages) blocked the interpreter while the IDE kept sending: FIFO_FULL (hardware 2026-11-25).
# The checksum table goes in on lines of 40 entries: every line stays well under Espruino's 2 KB
# input buffer (scripts/espruino_upload.py sends line by line).
rows = [",".join(str(c) for c in crcs[k:k + 40]) for k in range(0, len(crcs), 40)]
check = "var C=[%s];\n" % rows[0] + "".join("C=C.concat([%s]);\n" % r for r in rows[1:])
check += ("var F=require('Flash'),b=[],i=0;function K(){"
          "for(var n=0;n<8&&i<C.length;n++,i++){if((E.CRC32(F.read(4096,0x%x+i*4096))>>>0)!=C[i])b.push(i);}"
          "E.kickWatchdog();if(i<C.length){if(!(i%%32))print('checked '+i+'/'+C.length);setTimeout(K,20);}"
          "else print(b.length?'BAD PAGES '+b.join(','):'VERIFY OK %d bytes');}setTimeout(K,500);\n"
          ) % (BANK, size)
open(os.path.join(os.path.dirname(os.path.abspath(sys.argv[2])), "check_resources_espruino.js"),
     "w").write(check)

out = [
    "// PebbleOS system resources -> Rock external flash bank 0 (%d bytes, %d pages)." % (size, pages),
    "// Send to RAM from the Espruino Web IDE. Ends with VERIFY OK; if not, send it again.",
    "var F=require('Flash'),B=0x%x,Z={i:-1},Q={},bad=[];print('PROVISION START');" % BANK,
    "[function(){clearInterval();},function(){clearWatch();},function(){E.removeAllListeners();},"
    "function(){Bangle.removeAllListeners();},function(){NRF.removeAllListeners('disconnect');},"
    "function(){E.setFlags({unsafeFlash:1});}].forEach(function(f){try{f();}catch(e){}});",
    "function P(i,c){var a=B+i*4096;Z.i=i;Z.ok=(E.CRC32(F.read(4096,a))>>>0)==c;"
    "if(!Z.ok)F.erasePage(a);E.kickWatchdog();if(!(i%16))print('P '+i+(Z.ok?' ok':''));}",
    "function w(o,s){if(Z.ok||(o>>12)!=Z.i)return;F.write(atob(s),B+o);E.kickWatchdog();}",
]
# R() prints the result; defined early so the user can type R() if the last line is lost.
out.append("function R(){var n=Object.keys(Q).length;print(n<%d?'VERIFY INCOMPLETE '+n+'/%d checked -> send this script again':"
           "bad.length?'VERIFY FAILED pages '+bad.join(',')+' -> send this script again':'VERIFY OK %d bytes');}" % (pages, pages, size))
for i in todo:
    out.append("P(%d,%d);" % (i, crcs[i]))
    for o in range(i * PAGE, (i + 1) * PAGE, CHUNK):
        c = pack[o:o + CHUNK]
        if c != b"\xff" * CHUNK:               # erased flash already reads 0xFF
            out.append("w(%d,'%s');" % (o, base64.b64encode(c).decode()))
# Verify one page per line: a single long loop outlasts the IDE's prompt timeout (it then sends Ctrl+C).
out.append("var bad=[],Q={};function V(i,c){Q[i]=1;if((E.CRC32(F.read(4096,B+i*4096))>>>0)!=c)bad.push(i);E.kickWatchdog();}")
for i in todo:
    out.append("V(%d,%d);" % (i, crcs[i]))
if only is not None:
    out.append("print(bad.length?'REPAIR FAILED pages '+bad.join(','):'REPAIRED %d pages; run check_resources_espruino.js');" % len(todo))
else:
    out.append("R();")
open(sys.argv[2], "w").write("\n".join(out) + "\n")
print("provisioner: %d bytes pack, %d pages, %d lines, %d bytes script" % (size, pages, len(out), sum(len(l) + 1 for l in out)))
