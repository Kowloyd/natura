#!/usr/bin/env bash
# NATURA — Linux build. Run ONLY after explicit approval.
# Debian/Ubuntu deps: sudo apt install build-essential cmake git libasound2-dev libjack-jackd2-dev \
#   libfreetype-dev libfontconfig1-dev libx11-dev libxcomposite-dev libxcursor-dev libxext-dev \
#   libxinerama-dev libxrandr-dev libxrender-dev libgl1-mesa-dev
set -euo pipefail
cd "$(dirname "$0")/.."
cmake -B build-linux -DCMAKE_BUILD_TYPE=Release -DNATURA_BUILD_TESTS=ON
cmake --build build-linux --parallel
ctest --test-dir build-linux --output-on-failure
