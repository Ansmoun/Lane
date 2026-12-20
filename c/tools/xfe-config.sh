#!/bin/sh
set -eu

if [ "$#" -ne 2 ]; then
    echo "uso: xfe-config.sh GENERADO DESTINO" >&2
    exit 2
fi

generated=$1
target=$2
[ -f "$generated" ] || { echo "no existe $generated" >&2; exit 1; }
mkdir -p "$(dirname "$target")"

if [ ! -f "$target" ]; then
    for base in /usr/share/xfe/xferc /etc/xfe/xferc /usr/local/share/xfe/xferc; do
        if [ -f "$base" ]; then
            cp "$base" "$target"
            break
        fi
    done
fi
if [ ! -f "$target" ]; then
    cp "$generated" "$target"
    exit 0
fi

tmp="$target.tmp.$$"
trap 'rm -f "$tmp"' EXIT HUP INT TERM
awk -v generated="$generated" '
function emit_remaining(    i) {
    for (i = 1; i <= n; i++) {
        if (keys[i] in values) {
            print values[keys[i]]
            delete values[keys[i]]
        }
    }
}
BEGIN {
    in_generated = 0
    n = 0
    while ((getline line < generated) > 0) {
        if (line ~ /^\[SETTINGS\]/) {
            in_generated = 1
            continue
        }
        if (in_generated && line ~ /^\[/) in_generated = 0
        if (in_generated && line ~ /^[ \t]*[A-Za-z_][A-Za-z0-9_]*[ \t]*=/) {
            key = line
            sub(/[ \t]*=.*/, "", key)
            gsub(/[ \t]/, "", key)
            n++
            keys[n] = key
            values[key] = line
        }
    }
    close(generated)
}
/^\[/ {
    if (in_target) emit_remaining()
    in_target = ($0 ~ /^\[SETTINGS\]/)
    if (in_target) seen_settings = 1
    print
    next
}
in_target && /^[ \t]*[A-Za-z_][A-Za-z0-9_]*[ \t]*=/ {
    key = $0
    sub(/[ \t]*=.*/, "", key)
    gsub(/[ \t]/, "", key)
    if (key in values) {
        print values[key]
        delete values[key]
        next
    }
}
{ print }
END {
    if (in_target) emit_remaining()
    if (!seen_settings) {
        print ""
        print "[SETTINGS]"
        for (i = 1; i <= n; i++) print values[keys[i]]
    }
}
' "$target" > "$tmp"
mv "$tmp" "$target"
trap - EXIT HUP INT TERM
