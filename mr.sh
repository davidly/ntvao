#!/bin/bash
# Release build of ntvao on Linux or MacOS.
cd "$(dirname "$0")"

if [[ $(uname -s) == Darwin ]]; then
  # MacOS's g++ is clang: it can't link statically, has deprecated -Ofast, and takes -flto rather than -flto=auto.
  g++ -ggdb -flto -O3 -D NDEBUG -I . ntvao.cxx mos6502.cxx -o ntvao
else
  g++ -ggdb -flto=auto -Ofast -D NDEBUG -I . ntvao.cxx mos6502.cxx -o ntvao -static
fi
