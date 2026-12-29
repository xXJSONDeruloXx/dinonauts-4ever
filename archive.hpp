#pragma once
#include <algorithm>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace jeep
{
static_assert(sizeof(size_t) >= 8, "Build for a 64-bit target");
using Bytes = std::span<const uint8_t>;

inline Bytes slice(Bytes data, size_t start, size_t length)
{
    if (start > data.size() || length > data.size() - start)
        throw std::runtime_error("out-of-range data");
    return data.subspan(start, length);
}
inline uint32_t u16(Bytes data, size_t pos)
{
    auto b = slice(data, pos, 2);
    return b[0] | (uint32_t(b[1]) << 8);
}
inline uint32_t u32(Bytes data, size_t pos)
{
    auto b = slice(data, pos, 4);
    return u16(b, 0) | (u16(b, 2) << 16);
}
inline std::string key(std::string s)
{
    for (char &c : s)
    {
        if (c == '\\')
            c = '/';
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
    }
    return s;
}
struct Entry
{
    std::string name;
    Bytes bytes;
};
// Entry data borrows the caller's storage. Names are virtual and never
// interpreted as host filesystem paths.
inline std::vector<Entry> bag(Bytes data)
{
    if (u32(data, 0) != 0x24681357 || u32(data, 8) != data.size())
        throw std::runtime_error("invalid BAG header");
    size_t end = u32(data, 4), index = u32(data, 12), count = u16(data, 20);
    size_t names = 22 + count * 2;
    if (names > index || end > data.size() || end != index + count * 8 || u32(data, 16) != end ||
        count * 4 > data.size() - end)
        throw std::runtime_error("invalid BAG index");
    std::vector<Entry> entries;
    for (size_t i = 0; i < count; ++i)
    {
        size_t pos = u16(data, 22 + 2 * i);
        if (pos < names || pos >= index)
            throw std::runtime_error("invalid name offset");
        auto s = slice(data, pos, index - pos);
        auto nul = std::find(s.begin(), s.end(), 0);
        if (nul == s.begin() || nul == s.end())
            throw std::runtime_error("bad BAG name");
        size_t offset = u32(data, index + i * 8);
        if (offset < end + count * 4)
            throw std::runtime_error("data overlaps index");
        entries.push_back({key(std::string(s.begin(), nul)), slice(data, offset, u32(data, index + i * 8 + 4))});
    }
    return entries;
}

// Read regular files at the root of a 2048-byte-sector ISO 9660 volume.
inline std::vector<Entry> iso_root(Bytes data, bool includeFolders = false)
{
    constexpr size_t sector = 2048;
    Bytes pvd;
    for (size_t i = 16; i < 80; ++i)
    {
        auto d = slice(data, i * sector, sector);
        if (std::string(d.begin() + 1, d.begin() + 6) != "CD001" || d[0] == 255)
            break;
        if (d[0] == 1)
        {
            pvd = d;
            break;
        }
    }
    if (pvd.empty() || u16(pvd, 128) != sector)
        throw std::runtime_error("unsupported ISO volume");
    const auto volume = slice(data, 0, uint64_t(u32(pvd, 80)) * sector);
    auto extent = [&](Bytes rec) {
        if (rec.size() < 34 || rec[1] || rec[26] || rec[27] || (rec[25] & 128))
            throw std::runtime_error("unsupported ISO directory record");
        return slice(volume, uint64_t(u32(rec, 2)) * sector, u32(rec, 10));
    };
    auto root = extent(slice(pvd, 156, 34));
    std::vector<Entry> files;
    auto scan = [&](Bytes directory, std::string prefix, auto &&self) -> void {
        for (size_t pos = 0; pos < directory.size();)
        {
            size_t len = directory[pos];
            if (!len)
            {
                pos += sector - pos % sector;
                continue;
            }
            auto rec = slice(directory, pos, len);
            pos += len;
            auto bytes = extent(rec);
            auto id = slice(rec, 33, rec[32]);
            std::string name(id.begin(), id.end());
            auto path = prefix + key(name.substr(0, name.find(';')));
            if (rec[25] & 2)
            {
                if (includeFolders && prefix.empty() && !id.empty() && id[0] > 1)
                    self(bytes, path + "/", self);
            }
            else
                files.push_back({path, bytes});
            if (files.size() > 65536)
                throw std::runtime_error("too many disc records");
        }
    };
    scan(root, "", scan);
    return files;
}
} // namespace jeep
