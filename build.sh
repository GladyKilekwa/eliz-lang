#!/bin/bash

# Retrieve the second argument
command_option="$1"


# Define command mappings based on options
case $command_option in
  linux)
    command="clang++ -o eliz -I/usr/lib/llvm-14/include -D_GNU_SOURCE -D__STDC_CONSTANT_MACROS -D__STDC_FORMAT_MACROS -D__STDC_LIMIT_MACROS -L/usr/lib/llvm-14/lib -lLLVM-14 -std=c++17 src/main.cpp -w -fexceptions -lstdc++fs"
    ;;
  test)
    # command="clang++ -o tst -I/usr/lib/llvm-14/include -fno-exceptions -D_GNU_SOURCE -D__STDC_CONSTANT_MACROS -D__STDC_FORMAT_MACROS -D__STDC_LIMIT_MACROS -L/usr/lib/llvm-14/lib -lLLVM-14 -std=c++17 test.cpp -w -fexceptions -lstdc++fs"
    command="clang++ -o tst -std=c++17 test.cpp -w -fexceptions -lstdc++fs"
    ;;
  win)
    command="clang++ -o eliz -I"C:/Program Files/msys64/clang64/include" -stdlib=libc++ -D_FILE_OFFSET_BITS=64 -D__STDC_CONSTANT_MACROS -D__STDC_FORMAT_MACROS -D__STDC_LIMIT_MACROS -L"C:/Program Files/msys64/clang64/lib" -lLLVM-16 src/main.cpp -w -fexceptions -std=c++17"
    ;;
  *)
    echo "Missing argument. Please specify one of the following: linux, win, test"
    exit 1
    ;;
esac

# Execute the mapped command
eval "$command"
