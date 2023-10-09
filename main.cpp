#include <stdio.h>
#include <stdint.h>

typedef struct Point {
    uint64_t x;
    uint64_t y;
} Point;

int main() {
    printf("(%d, %d)\n", Point{ 78, 9 }.x, Point{ 78, 9 }.y);
}