#include <stdio.h>

typedef struct foo {
    char value;
} foo;

extern "C" int f(foo *self) {
    (*self).value = 'r';
    return 0;
}

int main() {
    foo g = {'H'};

    f(&g);

    // f.value = 'r';

    printf("%c\n", g.value);
}