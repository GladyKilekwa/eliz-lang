#include <stdio.h>

int f(int a) {
    return a * 2;
}

int foo(int a, int (*b)(int)) {
    b(a);
    return a;
}

int main() {
    int x = 90;
    foo(x, f);
}