#!/bin/bash
# Debug build of ntvao on Linux or MacOS.
cd "$(dirname "$0")"

if [[ $(uname -s) == Darwin ]]; then
  # MacOS's g++ is clang: it can't link statically and has deprecated -Ofast.
  g++ -ggdb -O3 -D DEBUG -I . ntvao.cxx mos6502.cxx -o ntvao
else
  g++ -ggdb -Ofast -D DEBUG -I . ntvao.cxx mos6502.cxx -o ntvao -static
fi
