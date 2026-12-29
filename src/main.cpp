#include <llvm/Config/llvm-config.h>

#include <iostream>

int main() {
    std::cout << "eliz, built with LLVM " << LLVM_VERSION_STRING << '\n';
    return 0;
}
