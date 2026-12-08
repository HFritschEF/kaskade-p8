#!/bin/sh
# Baut KASKADE P8 als VIBE-FM-Firmware: build/$ID.zip – auf das Fenster von VIBE FM VST ziehen.
# Braucht das VIBE FM SDK (github.com/Vibe-FM-SDK/vibe-fm-sdk) und einen Clang mit WebAssembly:
#   VIBE_SDK=/pfad/vibe-fm-sdk  CLANG=/pfad/clang  sh build.sh     (Zig 0.13: CLANG="zig cc")
set -e
HERE=$(cd "$(dirname "$0")" && pwd); ROOT="$HERE/../.."
SDK="${VIBE_SDK:?VIBE_SDK auf das VIBE FM SDK setzen}"; CC="${CLANG:-clang}"; LD="${WASM_LD:-wasm-ld}"
# PRESETS=fm1 baut die Variante mit den 14 Presets der FM-1-Firmware
ID=kaskade-p8; JSON="$HERE/firmware.json"; EXTRA=""
if [ "$PRESETS" = fm1 ]; then ID=kaskade-p8-fm1; JSON="$HERE/firmware-fm1.json"; EXTRA="-DKASKADE_FM1_PRESETS"; fi
OUT="$HERE/build"; OBJ="$OUT/obj"; rm -rf "$OBJ"; mkdir -p "$OBJ"
FLAGS="--target=wasm32 -nostdlib -ffreestanding -O2 -ffast-math -fno-builtin-memset -matomics -mbulk-memory -Wall -Wno-unused-function"
INC="-I$SDK/sdk/include -I$SDK/sdk/src -I$ROOT/fm1/app -I$ROOT/fm1/sdk/include -I$ROOT/fm1/app/synth"
[ -n "$SYSROOT" ] && INC="$INC -isystem $SYSROOT/include/wasm32-wasi"
for f in "$HERE/main.c" "$HERE/core.c" "$SDK/sdk/src/vibe_sdk.c" "$SDK/sdk/src/vibe_font.c"; do
  $CC $FLAGS $INC $EXTRA -c -o "$OBJ/$(basename "$f" .c).o" "$f"
done
$LD --no-entry --export-dynamic --export=__heap_base --export=__data_end --shared-memory --max-memory=67108864 \
    -z stack-size=262144 -o "$OUT/$ID.wasm" "$OBJ"/*.o
cp "$JSON" "$OUT/$ID.json"; [ -f "$HERE/icon.png" ] && cp "$HERE/icon.png" "$OUT/$ID.png"
(cd "$OUT" && rm -f $ID.zip && ID=$ID python3 -c "
import zipfile,os
i=os.environ['ID'];z=zipfile.ZipFile(i+'.zip','w',zipfile.ZIP_DEFLATED)
for f in [i+'.wasm',i+'.json',i+'.png']:
    os.path.exists(f) and z.write(f)")
echo "fertig: $OUT/$ID.zip – auf das Fenster von VIBE FM VST ziehen"
