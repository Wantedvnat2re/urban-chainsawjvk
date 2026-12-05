#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bin=$(mktemp)
trap 'rm -f "$bin"' EXIT
${CXX:-c++} -std=c++20 -O2 -Wall -Wextra -Wpedantic tests/core.cpp -o "$bin"
"$bin"
