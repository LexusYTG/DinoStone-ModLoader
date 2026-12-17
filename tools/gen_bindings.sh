#!/bin/bash
# Genera native/ModLoader/bindings.gen.h desde libUE4.so del APK del usuario.
# Uso: gen_bindings.sh        -> genera el header (necesita apk/bindings.spec)
#      gen_bindings.sh table  -> imprime "mangleado|demangleado"
r="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
spec="$r/tools/bindings.spec"; out="$r/native/ModLoader/bindings.gen.h"
t="${TMPDIR:-/tmp}/ue_gen.so"; tb="${TMPDIR:-/tmp}/ue_gen.tab"
apk="$(ls -1 "$r"/apk/original/*.apk 2>/dev/null | head -n 1)"
[ -n "$apk" ] || { echo "gen_bindings: falta apk/original/*.apk" >&2; exit 1; }
unzip -p "$apk" lib/arm64-v8a/libUE4.so > "$t" || { echo "gen_bindings: no extrae libUE4.so" >&2; exit 1; }
paste -d'|' <(nm -D -p --defined-only "$t" | cut -d' ' -f3-) <(nm -DC -p --defined-only "$t" | cut -d' ' -f3-) > "$tb"
rm -f "$t"
if [ "$1" = table ]; then cat "$tb"; rm -f "$tb"; exit 0; fi
[ -f "$spec" ] || { echo "gen_bindings: falta $spec" >&2; exit 1; }
{ echo "// GENERADO por tools/gen_bindings.sh. No editar, no versionar."; echo "#pragma once"
awk 'NR==FNR{i=index($0,"|"); d=substr($0,i+1); if(!(d in m)) m[d]=substr($0,1,i-1); next}
{i=index($0,"|"); if(i==0) next; id=substr($0,1,i-1); d=substr($0,i+1); s=(d in m)?m[d]:"";
 if(s=="") print "gen_bindings: no esta en libUE4.so: " d > "/dev/stderr";
 printf "static const char* const %s = \"%s\";\n", id, s}' "$tb" "$spec"; } > "$out"
rm -f "$tb"
echo "gen_bindings: $(grep -c '^static' "$out") simbolos -> $out"
