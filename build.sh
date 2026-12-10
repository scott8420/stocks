#!/usr/bin/env bash
# Stocks build. Deps:
#   Fedora:         sudo dnf install gtkmm4.0-devel spdlog-devel libsoup3-devel cmake gcc-c++
#   Ubuntu/Debian:  sudo apt install libgtkmm-4.0-dev libspdlog-dev libsoup-3.0-dev cmake g++
set -e
cd "$(dirname "${BASH_SOURCE[0]}")"
cmake -B build
cmake --build build -- -j"$(nproc)"
echo ""
echo "Built: ./build/stocks  and  ./build/stocks_selftest"
echo "Run:   ./build/stocks          (live quotes)"
echo "       ./build/stocks --demo   (offline demo quotes)"
