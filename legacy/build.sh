#!/bin/bash

llvm_prefix="$(brew --prefix llvm@14 2>/dev/null || true)"
if [ -z "$llvm_prefix" ] || [ ! -x "$llvm_prefix/bin/llvm-config" ]; then
  echo "LLVM 14 is required on macOS. Install it with: brew install llvm@14"
  exit 1
fi

clang++ -O3 -o ./build/eliz \
  $("$llvm_prefix/bin/llvm-config" --cxxflags --ldflags --system-libs --libs core orcjit native) \
  -std=c++17 src/main.cpp -w -fexceptions
