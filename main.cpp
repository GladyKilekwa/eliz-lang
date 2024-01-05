#include <iostream>
#include <string>
#include "include/basic.hpp"



int main(int argc, char** argv) {
    namespace json = bsc::JSON;
    auto f = json::JSONFile(argv[1] == NULL ? "myCfg.json" : argv[1]);
    f.setKey("name", new json::String("MyProject"))
    .setKey("version", new json::String("1.0.0"))
    .setKey("buildMode", new json::String("debug"))
    .setKey("outputFile", f["name"]);

    f.write();
    f = json::parseFile(argv[1] == NULL ? "myCfg.json" : argv[1]);
    std::cout << f.toString() << std::endl;
}
