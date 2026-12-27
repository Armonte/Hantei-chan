#!/bin/bash
# tools/ui/stage_open_ctest.sh <gonptechan.exe> <stage .dat> <out dir> : ctest `stage_open`.
# Opens a stage as the active tab under --headless (hidden window) and draws it. A stage tab has no character: tool
# windows that read the active tab's character crashed the editor here (0.1.10). Skipped (77) without the game file.
set -u
EXE="$1"; STAGE="$2"; OUT="$3"
W() { if command -v wslpath >/dev/null 2>&1; then wslpath -w "$1"; elif command -v cygpath >/dev/null 2>&1; then cygpath -w "$1"; else echo "$1"; fi; }
U() { if command -v wslpath >/dev/null 2>&1; then wslpath -u "$1"; elif command -v cygpath >/dev/null 2>&1; then cygpath -u "$1"; else echo "$1"; fi; }
[ -f "$(U "$STAGE")" ] || { echo "SKIP: $STAGE not found"; exit 77; }
rm -rf "$OUT"; mkdir -p "$OUT"
cp "$EXE" "$OUT/gonptechan.exe"
printf 'openany %s\nwaitms 500\ncaptureview %s\\stage.png\nquit\n' "$STAGE" "$(W "$OUT")" > "$OUT/script.txt"
(cd "$OUT" && timeout 60 ./gonptechan.exe --headless --ui-script "$(W "$OUT")\\script.txt" </dev/null); rc=$?
[ $rc -eq 0 ] || { echo "FAIL: exit $rc"; exit 1; }
[ -s "$OUT/stage.png" ] || { echo "FAIL: no picture of the stage view"; exit 1; }
echo "OK $STAGE"
