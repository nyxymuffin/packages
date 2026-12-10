#!/bin/sh
# Tests imbe-vocoder's --external path against ambe-stub.c.
# usage: run.sh path/to/imbe-vocoder
set -eu
bin=$1
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
cc -shared -fPIC -o "$dir/libstub.so" "$(dirname "$0")/ambe-stub.c"
head -c 320 /dev/zero > "$dir/pcm"
fail() { echo "FAIL: $*"; exit 1; }

# The stub is used: its fixed codeword comes out, and decodes to 1234.
"$bin" --external "$dir/libstub.so" encode < "$dir/pcm" > "$dir/cw" 2> "$dir/err"
[ "$(od -An -tx1 "$dir/cw" | tr -d ' \n')" = "aaaaaaaaaaaaaaaaaaaaaa" ] || fail "stub codeword not used"
grep -q "using external vocoder" "$dir/err" || fail "no 'using' message"
"$bin" --external "$dir/libstub.so" decode < "$dir/cw" > "$dir/out" 2>/dev/null
[ "$(od -An -td2 -N2 "$dir/out" | tr -d ' ')" = "1234" ] || fail "stub decode not used"

# Missing, crashing, hanging and non-vocoder libraries fall back to dvmvocoder.
for case in missing crash hang notavocoder; do
	lib=$dir/libstub.so; envset=
	case $case in
	missing) lib=$dir/nope.so ;;
	crash) envset=AMBE_STUB_CRASH=1 ;;
	hang) envset=AMBE_STUB_HANG=1 ;;
	notavocoder) lib=$(ldconfig -p 2>/dev/null | awk '/libm\.so\.6 /{print $NF; exit}'); lib=${lib:-/usr/lib/libm.so.6} ;;
	esac
	env $envset "$bin" --external "$lib" encode < "$dir/pcm" > "$dir/cw" 2> "$dir/err" || fail "$case: exited non-zero"
	[ "$(wc -c < "$dir/cw")" -eq 11 ] || fail "$case: no codeword"
	grep -q "using dvmvocoder" "$dir/err" || fail "$case: no fallback message"
done

# No --external: dvmvocoder, silently.
"$bin" encode < "$dir/pcm" > "$dir/cw" 2> "$dir/err"
[ ! -s "$dir/err" ] || fail "unexpected stderr without --external"
echo PASS
