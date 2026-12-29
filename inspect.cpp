#include "archive.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>

int main(int argc, char **argv)
try
{
    if (argc != 2)
        throw std::runtime_error("usage: jeep-inspect FILE.iso|FILE.bag");
    std::filesystem::path path(argv[1]);
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    auto size = file.tellg();
    if (size <= 0 || size > 1024 * 1024 * 1024)
        throw std::runtime_error("unreadable or oversized input");
    std::vector<uint8_t> data(static_cast<size_t>(size));
    if (!file.seekg(0).read(reinterpret_cast<char *>(data.data()), size))
        throw std::runtime_error("short read");
    std::vector<jeep::Entry> files;
    if (jeep::key(path.extension().string()) == ".bag")
        files.push_back({"input.bag", data});
    else
        files = jeep::iso_root(data);
    size_t archives = 0, entries = 0, bytes = 0;
    std::map<std::string, size_t> types;
    for (auto &f : files)
    {
        if (!f.name.ends_with(".bag"))
            continue;
        ++archives;
        for (auto &e : jeep::bag(f.bytes))
        {
            ++entries;
            bytes += e.bytes.size();
            auto dot = e.name.rfind('.');
            auto ext = dot == std::string::npos ? "" : e.name.substr(dot + 1);
            if (ext.size() > 8 || ext.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789") != std::string::npos)
                ext = "other";
            ++types[ext];
        }
    }
    if (!archives)
        throw std::runtime_error("no root BAG archives");
    std::cout << "{\"archives\":" << archives << ",\"entries\":" << entries << ",\"bytes\":" << bytes << ",\"types\":{";
    bool first = true;
    for (auto &[ext, count] : types)
    {
        std::cout << (first ? "" : ",") << '"' << ext << "\":" << count;
        first = false;
    }
    std::cout << "}}\n";
    return 0;
}
catch (const std::exception &e)
{
    std::cerr << e.what() << '\n';
    return 1;
}
