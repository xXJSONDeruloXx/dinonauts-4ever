#include "archive.hpp"
#include <iostream>

using Buffer = std::vector<uint8_t>;
void put(Buffer &b, size_t pos, uint32_t n)
{
    for (unsigned i = 0; i < 4; ++i)
        b.at(pos + i) = uint8_t(n >> (8 * i));
}
void expect(bool ok)
{
    if (!ok)
        throw std::logic_error("unexpected archive result");
}
template <class Fn> void rejects(Fn fn)
{
    try
    {
        fn();
    }
    catch (const std::runtime_error &)
    {
        return;
    }
    throw std::logic_error("accepted invalid input");
}
int main()
{
    Buffer b(46);
    put(b, 0, 0x24681357);
    put(b, 4, 41);
    put(b, 8, 46);
    put(b, 12, 33);
    put(b, 16, 41);
    b[20] = 1;
    b[22] = 24;
    std::string name = "A\\B.TEST";
    std::copy(name.begin(), name.end(), b.begin() + 24);
    put(b, 33, 45);
    put(b, 37, 1);
    b[45] = 123;
    auto entries = jeep::bag(b);
    expect(entries.size() == 1 && entries[0].name == "a/b.test" && entries[0].bytes[0] == 123);
    for (size_t n = 0; n < b.size(); ++n)
        rejects([&] { jeep::bag(jeep::Bytes(b).first(n)); });
    for (int pos : {0, 4, 8, 12, 16, 20, 22, 32, 33, 37})
    {
        auto broken = b;
        broken[pos] = 255;
        rejects([&] { jeep::bag(broken); });
    }
    auto overlap = b;
    put(overlap, 33, 44);
    rejects([&] { jeep::bag(overlap); });
    constexpr size_t block = 2048, p = 16 * block, r = 18 * block;
    Buffer iso(20 * block);
    iso[p] = 1;
    std::string magic = "CD001";
    std::copy(magic.begin(), magic.end(), iso.begin() + p + 1);
    put(iso, p + 80, 20);
    put(iso, p + 128, block);
    put(iso, p + 158, 18);
    put(iso, p + 166, block);
    iso[r] = 40;
    put(iso, r + 2, 19);
    put(iso, r + 10, 46);
    std::string id = "X.BAG;1";
    iso[r + 32] = 7;
    std::copy(id.begin(), id.end(), iso.begin() + r + 33);
    std::copy(b.begin(), b.end(), iso.begin() + 19 * block);
    auto files = jeep::iso_root(iso);
    expect(files.size() == 1 && files[0].name == "x.bag");
    expect(jeep::bag(files[0].bytes).at(0).bytes[0] == 123);
    for (int pos : {int(p + 1), int(p + 80), int(p + 158), int(r + 2), int(r + 32)})
    {
        auto broken = iso;
        broken[pos] = 255;
        rejects([&] { jeep::iso_root(broken); });
    }
    std::cout << "BAG and ISO checks passed\n";
}
