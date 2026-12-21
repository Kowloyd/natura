#!/usr/bin/env bash
# NATURA — macOS universal build (arm64 + x86_64). Run ONLY after explicit approval.
set -euo pipefail
cd "$(dirname "$0")/.."
cmake -B build-mac -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DNATURA_BUILD_TESTS=ON
cmake --build build-mac --config Release --parallel
ctest --test-dir build-mac -C Release --output-on-failure
