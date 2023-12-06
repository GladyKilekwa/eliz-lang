// #include "include/basic.hpp"
#include <iostream>
#include <vector>
#include <algorithm>

int main(int argc, char **argv) {
    auto i = 324;
    int digit;
    int numDigit = 0;
    std::vector<int> v;

    std::cout << i << " will be separated to: \n";
    while(i > 0) {
        digit = i % 10;
        i /= 10;
        numDigit++;

        v.push_back(digit);
    }
    
    for (auto it = v.rbegin(); it != v.rend(); it++) {
        std::cout << *it << ",\n";
    }
}