#!/bin/sh
# Run on Linux with Wine (32-bit Windows support) and the i686 MinGW compiler.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -f "$work/settings-test.exe" "$work/old-aro.ini" "$work/empty-aro.ini" "$work/custom-aro.ini"; rmdir "$work"' EXIT
printf '[ARO]\r\nRandomOpponents=1\r\n' > "$work/old-aro.ini"
printf '[ARO]\r\nKeepOpponentsIn=\r\n' > "$work/empty-aro.ini"
printf '[ARO]\r\nKeepOpponentsIn=2191016\r\n' > "$work/custom-aro.ini"
${CXX:-i686-w64-mingw32-g++} -Wall -Wextra -static -std=c++17 -Isrc \
  tests/settings_test.cpp src/core.cpp -o "$work/settings-test.exe"
for ini in "$work/missing-aro.ini" "$work/old-aro.ini" "$work/empty-aro.ini" "$work/custom-aro.ini" "$PWD/dist/scripts/ARO.ini"; do
  win_ini=$(winepath -w "$ini")
  wine "$work/settings-test.exe" "$win_ini"
done
