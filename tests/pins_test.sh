#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -f "$work/pins-test.exe" "$work/state.ini" "$work/malformed.ini"; rmdir "$work"' EXIT
printf '[EasyDrive]\r\nPins=8,8,invalid,-1,4,12oops,2,99999999999999999999,2147483647\r\n' > "$work/malformed.ini"
${CXX:-i686-w64-mingw32-g++} -Wall -Wextra -static -std=c++17 -Isrc \
    tests/pins_test.cpp src/pins.cpp -o "$work/pins-test.exe"
state=$(winepath -w "$work/state.ini")
for phase in write reload-clear cleared; do
    wine "$work/pins-test.exe" "$phase" "$state"
done
wine "$work/pins-test.exe" malformed "$(winepath -w "$work/malformed.ini")"
wine "$work/pins-test.exe" write-error "$(winepath -w "$work/nonexistent/state.ini")"
