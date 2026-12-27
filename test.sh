#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p build
for file in tests layout_tests; do
    "${CXX:-c++}" -std=c++17 -Wall -Wextra -O2 "$file.cpp" -o "build/$file"
    "build/$file"
done
