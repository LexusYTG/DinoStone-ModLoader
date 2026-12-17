#!/bin/bash
# Uso: ue_find.sh <regex> [max]  -> firmas demanglеadas de libUE4.so que coinciden
d="$(dirname "$(readlink -f "$0")")"
"$d/gen_bindings.sh" table | cut -d'|' -f2- | grep -iE -- "$1" | sort -u | cut -c1-150 | head -n "${2:-30}"
