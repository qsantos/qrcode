#!/bin/sh
# Regression tests
#
# Usage: tests/run.sh [path/to/qrcode]
#
# - every tests/decode/NAME.pbm must decode to the content of NAME.txt
# - every tests/invalid/*.pbm must be rejected with exit status 1
# - every string passed to check_roundtrip must survive encoding and decoding

QRCODE=${1:-./qrcode}
DIR=$(dirname "$0")
failures=0

# make sanitizer reports (when built with -fsanitize) distinct from status 1
export ASAN_OPTIONS="exitcode=99:$ASAN_OPTIONS"
export UBSAN_OPTIONS="exitcode=99:halt_on_error=1:$UBSAN_OPTIONS"

fail()
{
	echo "FAIL: $*"
	failures=$((failures + 1))
}

# print the first 80 characters of $1
shorten()
{
	printf '%s' "$1" | head -c 80
}

# print the character $1 repeated $2 times
repeat()
{
	printf "%$2s" "" | tr ' ' "$1"
}

check_roundtrip()
{
	actual=$("$QRCODE" -n -e "$1" | timeout 10 "$QRCODE" -d 2>&1)
	[ "$actual" = "$1" ] || fail "round trip of '$(shorten "$1")': got '$(shorten "$actual")'"
}

for image in "$DIR"/decode/*.pbm
do
	actual=$(timeout 10 "$QRCODE" -d "$image" 2>&1)
	expected=$(cat "${image%.pbm}.txt")
	[ "$actual" = "$expected" ] || fail "$image: got '$(shorten "$actual")'"
done

for image in "$DIR"/invalid/*.pbm
do
	timeout 10 "$QRCODE" -d "$image" > /dev/null 2>&1
	status=$?
	[ $status -eq 1 ] || fail "$image: exit status $status instead of 1"
done

check_roundtrip 'Hello, World!'
check_roundtrip 'héllo wörld'
check_roundtrip 'aB123456!'                        # byte, then numeric segments
check_roundtrip 'hello ABCDEFGHIJKLMN 1234567 end' # byte, alphanumeric, numeric
check_roundtrip "$(repeat 1 41)"                   # fills version 1-L exactly
check_roundtrip "$(repeat a 858)"                  # version 20
check_roundtrip "$(repeat A 2131)"                 # version 27, alphanumeric
check_roundtrip "$(repeat 1 3516)"                 # version 27, numeric
check_roundtrip "$(repeat a 2953)"                 # largest, byte
check_roundtrip "$(repeat A 4296)"                 # largest, alphanumeric
check_roundtrip "$(repeat 1 7089)"                 # largest, numeric

actual=$(printf 'abc' | "$QRCODE" -n -f | timeout 10 "$QRCODE" -d 2>&1)
[ "$actual" = abc ] || fail "encoding from the standard input: got '$(shorten "$actual")'"

if [ $failures -ne 0 ]
then
	echo "$failures test(s) failed"
	exit 1
fi
echo "All tests passed"
