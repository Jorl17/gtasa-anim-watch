#!/bin/sh
# Builds AppRecipes.AnimWatch.asi. The compilers of llvm-mingw must be in PATH.
set -e
cd "$(dirname "$0")"
i686-w64-mingw32-clang -O2 -Wall -Wextra -shared -static -s -o AppRecipes.AnimWatch.asi anim_watch.c
