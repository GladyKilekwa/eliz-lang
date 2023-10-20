#include "include/basic.hpp"

bsc::Any print(bsc::Any v) {
    std::cout << v.get<std::string>() << std::endl;
    return 0;
}

int main(int argc, char **argv)
{
    print(std::string("Hello, world!!"));
}





// int main() {
//     std::vector<double> v1 = {1, 2, 10};

//     auto v2 = bsc::transformTo<double, std::string>(
//         v1, [](auto v) {
//             return "\""+std::to_string(v)+"\"";
//         }
//     );

//     std::cout << bsc::join(v1, ", ") << std::endl;
//     std::cout << bsc::join(v2, ", ") << std::endl;
// }

