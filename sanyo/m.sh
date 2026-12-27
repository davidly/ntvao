#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"
if ! pkg-config --exists sdl2 && [[ -r "$HOME/.local/share/ntv-crt/env.sh" ]]; then
    source "$HOME/.local/share/ntv-crt/env.sh"
fi
pkg-config --print-errors --exists sdl2
${CXX:-c++} -std=c++17 -O3 -DNDEBUG -DNTVAO_SANYO -I.. ${CXXFLAGS:-} $(pkg-config --cflags sdl2) \
    ../ntvao.cxx ../mos6502.cxx -o "${SANYO_OUTPUT:-sanyo}" ${LDFLAGS:-} $(pkg-config --libs sdl2)
