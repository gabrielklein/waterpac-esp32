#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
out=$(mktemp -d)
trap 'rm -f "$out"/{access,firmware,profiles,water_color}; rmdir "$out"' EXIT
for test in access firmware profiles water_color; do
  "${CXX:-g++}" -std=c++11 -Itests/stubs -Wall -Wextra "tests/$test.cpp" -o "$out/$test"
  "$out/$test"
done
python3 tests/test_mqtt.py
