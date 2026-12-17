#!/data/data/com.termux/files/usr/bin/bash
# amkmodloader.sh - va en native/ModLoader/
# Compila Lua + modloader.cpp y deja todas las .so en build/output/
# Salida 0 = OK. Cualquier otra = falló y build/output no se toca.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DEPS="$ROOT/deps"
OUT="$ROOT/build/output"
ABI="arm64-v8a"

die() { echo "ERROR: $*" >&2; exit 1; }

for t in clang clang++ find unzip; do
  command -v "$t" >/dev/null || die "falta el comando $t"
done
READELF="$(command -v readelf || command -v llvm-readelf)" || die "falta readelf"
case "$(clang++ -dumpmachine)" in
  aarch64*) ;;
  *) die "clang++ no apunta a aarch64" ;;
esac
[ -f "$ROOT/modloader.cpp" ] || die "no está $ROOT/modloader.cpp"
[ -d "$DEPS" ] || die "no está $DEPS"

# Temporal en $TMPDIR, se borra solo al terminar
TMP="$(mktemp -d "${TMPDIR:-/data/data/com.termux/files/usr/tmp}/amkmodloader.XXXXXX")"
trap 'rm -rf "$TMP"' EXIT
mkdir -p "$TMP/out" "$TMP/aar"

# --- Lua 5.4.8 ---
LUA_H="$(find "$DEPS" -type f -name lua.h -path '*5.4.8*' -print -quit)"
[ -n "$LUA_H" ] || die "no encuentro lua.h de 5.4.8 dentro de deps/"
LUA_SRC="$(dirname "$LUA_H")"

# --- ShadowHook 1.1.1 (desde código) ---
SH_SRC="$ROOT/deps/shadowhook-src/shadowhook/src/main/cpp"
SH_LIBDIR="$ROOT/build/shadowhook"
SH_H="$(find "$SH_SRC" -type f -name shadowhook.h -print -quit)"
[ -n "$SH_H" ] || die "no está el código de ShadowHook en deps/shadowhook-src"
mkdir -p "$SH_LIBDIR"
if [ ! -f "$SH_LIBDIR/libshadowhook.so" ]; then
  echo "CC  shadowhook"
  inc="$(find "$SH_SRC" -type d ! -path '*/arch/arm' | sed 's/^/-I/')"
  src="$(find "$SH_SRC" -name '*.c' ! -path '*/arch/arm/*' ! -path '*/nothing/*')"
  clang -std=gnu17 -O2 -fPIC -shared $inc $src -llog -Wl,-soname,libshadowhook.so -o "$SH_LIBDIR/libshadowhook.so"
  clang -O2 -fPIC -shared "$SH_SRC"/nothing/*.c -Wl,-soname,libshadowhook_nothing.so -o "$SH_LIBDIR/libshadowhook_nothing.so"
fi

echo "Lua:        $LUA_SRC"
echo "ShadowHook: $SH_LIBDIR"

# --- Huellas: solo se recompila lo que cambió de contenido ---
OBJ="$ROOT/build/obj"
mkdir -p "$OBJ/lua" "$OUT"
hash() { sha256sum | cut -d' ' -f1; }
same() { [ -f "$1" ] && [ "$(cat "$1")" = "$2" ]; }
CXXSO="${PREFIX:-/data/data/com.termux/files/usr}/lib/libc++_shared.so"
BASE="$(clang++ --version; cat "${BASH_SOURCE[0]}")"
LUA_KEY="$({ echo "$BASE"; cat "$LUA_SRC"/*.[ch]; } | hash)"
MOD_KEY="$({ echo "$BASE"; cat "$ROOT/modloader.cpp" "$LUA_SRC"/*.h* "$SH_H"
  find "$ROOT" -maxdepth 1 -name '*.h*' -exec cat {} +; } | hash)"
LINK_KEY="$({ echo "$LUA_KEY $MOD_KEY"; cat "$SH_LIBDIR"/*.so
  if [ -f "$CXXSO" ]; then cat "$CXXSO"; fi; } | hash)"

if same "$OBJ/link.key" "$LINK_KEY" && [ -f "$OUT/libmodloader.so" ] && [ -f "$OUT/libshadowhook.so" ]; then
  echo "Nativas sin cambios: no se recompila."
  exit 0
fi

# --- Compilar Lua (como C) ---
if same "$OBJ/lua.key" "$LUA_KEY"; then
  echo "Lua sin cambios"
else
  rm -f "$OBJ/lua.key" "$OBJ"/lua/*.o
  for c in "$LUA_SRC"/*.c; do
    n="$(basename "$c" .c)"
    case "$n" in lua|luac|onelua) continue ;; esac
    echo "CC  $n.c"
    clang -std=gnu11 -O2 -fPIC -DLUA_USE_POSIX -c "$c" -o "$OBJ/lua/$n.o"
  done
  echo "$LUA_KEY" > "$OBJ/lua.key"
fi

# --- Compilar modloader ---
if same "$OBJ/mod.key" "$MOD_KEY" && [ -f "$OBJ/modloader.o" ]; then
  echo "modloader.cpp sin cambios"
else
  rm -f "$OBJ/mod.key"
  echo "CXX modloader.cpp"
  clang++ -std=c++17 -O2 -fPIC -I"$LUA_SRC" -I"$(dirname "$SH_H")" \
    -c "$ROOT/modloader.cpp" -o "$OBJ/modloader.o"
  echo "$MOD_KEY" > "$OBJ/mod.key"
fi

echo "LD  libmodloader.so"
clang++ -shared -Wl,--no-undefined -Wl,-soname,libmodloader.so \
  "$OBJ"/modloader.o "$OBJ"/lua/*.o -L"$SH_LIBDIR" -lshadowhook -llog -ldl -lm \
  -o "$TMP/out/libmodloader.so"

# Todas las .so de ShadowHook (puede traer más de una)
cp "$SH_LIBDIR"/*.so "$TMP/out/"

# --- NEEDED ---
echo
echo "NEEDED de libmodloader.so:"
NEEDED="$("$READELF" -d "$TMP/out/libmodloader.so" | grep NEEDED)"
echo "$NEEDED"

if grep -q 'libc++_shared.so' <<<"$NEEDED"; then
  [ -f "$CXXSO" ] || die "pide libc++_shared.so y no está en $CXXSO"
  cp "$CXXSO" "$TMP/out/"
  echo "-> agrego libc++_shared.so a la salida"
fi

# --- Publicar: reemplaza solo las .so de build/output ---
rm -f "$OUT"/*.so
cp "$TMP/out/"*.so "$OUT/"
echo "$LINK_KEY" > "$OBJ/link.key"

echo
echo "OK. Librerías en $OUT:"
ls -l "$OUT"
