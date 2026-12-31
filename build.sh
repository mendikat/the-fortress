#!/bin/sh
# Compila THE FORTRESS (FORT.EXE) y el editor de Ken (BUILD.EXE) para DOS/4GW con Open Watcom 2.
# Uso: ./build.sh [--forge]   (--forge regenera antes arte, paleta y mapas con tools/forge)
# Deja todo lo necesario para jugar en run/.
set -e
ROOT="$(cd "$(dirname "$0")" && pwd)"
WATCOM_DIR="$ROOT/vendor/watcom"
export WATCOM="$(cygpath -w "$WATCOM_DIR")"
export INCLUDE="$WATCOM\\h"
export PATH="$WATCOM_DIR/binnt64:$WATCOM_DIR/binnt:$PATH"

if [ "$1" = "--forge" ]; then
  dotnet run -c Release --project "$ROOT/tools/forge" -- "$(cygpath -w "$ROOT")"
fi

OUT="$ROOT/build/obj"
mkdir -p "$OUT" "$ROOT/run"
cp "$ROOT"/engine/* "$OUT"/
cp "$ROOT"/game/*.H "$OUT"/
# el fuente del juego va en UTF-8; el de DOS, en CP850 (la fuente del juego usa esos códigos)
iconv -f UTF-8 -t CP850 "$ROOT/game/FORT.C" > "$OUT/fort.c"
cd "$OUT"

# Mismas opciones que el MAKEFILE de Ken, con -bt=dos (Open Watcom compila para Windows si no se dice)
C="-bt=dos -zq -s"
wcc386 fort    $C -5r -orb
wcc386 engine  $C -5r -orb
wcc386 cache1d $C -5r -orb
wcc386 build   $C -5r -orb
wcc386 bstub   $C -5r -orb
wcc386 kdmeng  $C -4r -or -zu # sonido de Ken; -zu: su interrupción corre con otra pila (SS != DS)
wasm -zq a.asm
wasm -zq k.asm

wlink system dos4g op q name fort.exe  f fort f engine f cache1d f a f kdmeng f k
wlink system dos4g op q name build.exe f build f engine f cache1d f a f bstub

cp fort.exe build.exe "$ROOT/run/"
cp "$WATCOM_DIR/binw/dos4gw.exe" "$ROOT/run/"
cp "$ROOT/engine/BUILDLIC.TXT" "$ROOT/run/"
echo "Listo: $ROOT/run/fort.exe"
