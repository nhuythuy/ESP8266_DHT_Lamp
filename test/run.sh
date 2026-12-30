#!/bin/sh
# PC tests for the DHT decoding and the lamp command. No board needed.
set -e
cd "$(dirname "$0")"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
g++ -std=c++17 -Wall -Wextra -o "$out/t" test_pure.cpp
"$out/t"
