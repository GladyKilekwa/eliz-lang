#include <iostream>
#include "include/basic.hpp"

int main(int argc, char **argv) {
    std::string s (argv[1]);
    std::string t (argv[2]);
    std::cout << "L Dist: " << bsc::levenshteinDist(s, t, s.size(), t.size()) << "\n";
    return 0;
}