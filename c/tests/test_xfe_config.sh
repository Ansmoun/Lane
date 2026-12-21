#!/bin/sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT HUP INT TERM

cat >"$TMP/generated" <<'EOF'
[SETTINGS]
font = Noto Sans,110,normal,regular
basecolor = #282828
selbackcolor = #d79921
EOF
cat >"$TMP/target" <<'EOF'
[SETTINGS]
font = Old,100,normal,regular
customkeep = yes

[KEYBINDINGS]
quit=Ctrl-Q
EOF

"$ROOT/tools/xfe-config.sh" "$TMP/generated" "$TMP/target"
grep -q 'font = Noto Sans,110,normal,regular' "$TMP/target"
grep -q 'basecolor = #282828' "$TMP/target"
grep -q 'selbackcolor = #d79921' "$TMP/target"
grep -q 'customkeep = yes' "$TMP/target"
grep -q 'quit=Ctrl-Q' "$TMP/target"

cat >"$TMP/without-settings" <<'EOF'
[KEYBINDINGS]
quit=Ctrl-Q
EOF
"$ROOT/tools/xfe-config.sh" "$TMP/generated" "$TMP/without-settings"
grep -q '\[SETTINGS\]' "$TMP/without-settings"
grep -q 'quit=Ctrl-Q' "$TMP/without-settings"
grep -q 'basecolor = #282828' "$TMP/without-settings"

echo 'test_xfe_config: TODO OK'
