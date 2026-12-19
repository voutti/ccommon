#!/bin/sh
# Build the C64 OS application bundle "Hello World" with Oscar64.
#   ./build.sh        build build/HelloWorld/ (main.o, menu.m, about.t)
# Copy the three files into "os/applications/Hello World/" on the C64 OS
# drive (main.o as PRG, menu.m and about.t as SEQ).
# Set OSCAR64 if oscar64 is not on PATH.
set -eu
cd "$(dirname "$0")"

OSCAR64="${OSCAR64:-oscar64}"
RUNTIME=../../..                 # c64os.c, c64os.h, generated/, scripts/
TOOLS=../../../../tools          # ascii2petscii.py for menu.m and about.t
APP_NAME="HelloWorld"
# Last byte of the application image. C64 OS allocates every page the file
# covers, so keep this as low as the build allows: the remaining pages are
# needed for Utilities and for loading the next application on quit.
APP_END=0x12ff

for tool in "$OSCAR64" python3; do
    command -v "$tool" >/dev/null 2>&1 || { printf 'Missing tool: %s\n' "$tool" >&2; exit 1; }
done

# The generated SDK header is committed; regenerate only if the SDK is cloned
# (fetch it with ../../../scripts/sync-c64os-sdk.sh).
if [ -d "$RUNTIME/sdk/c64os-dev/.git" ]; then
    python3 "$RUNTIME/scripts/generate_c64os_sdk.py"
fi

BUNDLE="build/$APP_NAME"
mkdir -p "$BUNDLE"

"$OSCAR64" -g -n -O1 -tm=c64 -tf=bin -i="$RUNTIME" -rt="$RUNTIME/c64os.c" \
    -dC64OS_APP_END="$APP_END" -o=build/main.bin main.c

python3 - "$BUNDLE" "$APP_END" "$TOOLS" <<'PY'
import sys
from pathlib import Path

bundle = Path(sys.argv[1])
limit = int(sys.argv[2], 0) + 1
payload = Path('build/main.bin').read_bytes()

APPBASE = 0x0900
end = APPBASE + len(payload)
if end > limit:
    raise SystemExit(f'main.o too large: ends at ${end:04x}, limit ${limit:04x}')
vectors = [payload[i] | (payload[i + 1] << 8) for i in range(0, 10, 2)]
for i, v in enumerate(vectors[:3]):
    if not APPBASE <= v < end:
        raise SystemExit(f'vector {i} points outside the binary: ${v:04x}')
if vectors[3] != 0x02B2 or vectors[4] != 0x02B2:
    raise SystemExit('freeze/thaw vectors must be raw_rts ($02B2)')
(bundle / 'main.o').write_bytes(bytes((APPBASE & 0xFF, APPBASE >> 8)) + payload)

sys.path.insert(0, sys.argv[3])
sys.dont_write_bytecode = True
from ascii2petscii import ascii_to_petscii as petscii

menu = Path('menu.ascii').read_text()
if not menu.endswith('\n'):
    menu += '\n'
(bundle / 'menu.m').write_bytes(petscii(menu) + b'\x0d')  # file ends with two CRs
lines = Path('about.ascii').read_text().strip('\n').split('\n')
if len(lines) != 4:
    raise SystemExit('about.ascii must have exactly 4 lines')
(bundle / 'about.t').write_bytes(petscii('\n'.join(lines) + '\n'))

print(f'main.o: ${APPBASE:04x}-${end - 1:04x} ({len(payload)} bytes + 2 header)')
PY

printf 'Bundle ready: %s\n' "$BUNDLE"
