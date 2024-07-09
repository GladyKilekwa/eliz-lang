#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <cstdint>
#include <iomanip>
#include <algorithm>
#include <map>

/**
 * @brief Read a configuration file and returns a map with all the keys and values
 *
 * @param file
 * @return std::map<std::string, std::string>
 */
auto read_config(std::string path) -> std::map<std::string, std::string>
{
#define READ_CONFIG_IGNORE_WS()          \
    while (std::isspace(issline.peek())) \
    {                                    \
        issline.get();                   \
    }
    std::map<std::string, std::string> result;
    auto file = std::ifstream(path, std::ios::in);
    std::string line;
    std::stringstream issline;
    while (!file.eof() && std::getline(file, line))
    {
        issline = std::stringstream(line);
        READ_CONFIG_IGNORE_WS()
        std::string key;
        std::string value;
        // Ignore lines that starts with a '#' (comments)
        if (issline.peek() == '#')
            continue;

        if (std::getline(issline, key, '='))
        {
            READ_CONFIG_IGNORE_WS()
            std::getline(issline, value);
            key.erase(remove_if(key.begin(), key.end(), isspace), key.end());
            result[key] = value;
        }
    }

    return result;
}

void printMap(std::map<std::string, std::string> map)
{
    std::cout << "{\n";
    for (auto &[key, val] : map)
    {
        std::cout << std::setw(3) << "" << (key.empty() ? "<empty>" : key) << ": " << (val.empty() ? "<empty>" : val) << std::endl;
    }
    std::cout << "}\n";
}

int main()
{
    auto m = read_config("config.cfg");
    printMap(m);

    return 0;
}