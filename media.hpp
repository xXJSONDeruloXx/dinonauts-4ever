#pragma once
#include "archive.hpp"
#include "mapped_disc.hpp"
#include "pinball.hpp"
#include <optional>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
namespace jeep
{
using Palette = std::array<uint32_t, 256>;
inline int nearestInk(const Palette &palette, uint32_t color)
{
    int best = 200000, ink = 0;
    for (int m = 0; m < 16; ++m)
    {
        int error = 0;
        for (int shift : {0, 8, 16})
        {
            // JEEP matches colors at VGA DAC precision before displaying the full RGB ink.
            int diff = int((color >> (shift + 2)) & 63) - int((palette[m] >> (shift + 2)) & 63);
            error += diff * diff;
        }
        if (error < best)
        {
            best = error;
            ink = m;
        }
    }
    return ink;
}
inline int be(Bytes b, size_t p)
{
    auto a = slice(b, p, 2);
    return a[0] * 256 + a[1];
}
inline uint32_t big(Bytes b, size_t p)
{
    return uint32_t(be(b, p)) * 65536 + be(b, p + 2);
}
inline std::string str(Bytes b)
{
    return {b.begin(), b.end()};
}
struct Frame
{
    int w = 0, h = 0, x = 0, y = 0, mask = -1;
    std::vector<uint8_t> pixels;
};
struct Step
{
    int id, x, y;
};
struct Image
{
    unsigned clipped = 0, recoveredRows = 0;
    Palette pal{};
    std::vector<Frame> frames;
    std::vector<Step> steps;
    // ByteRun1 packets end at row boundaries. After an overrun we can
    // recover an intact suffix if all its packet boundaries agree on the
    // new alignment. Refuse ambiguous or large repairs.
    static unsigned recover(Frame &frame, const Frame &next, Bytes body)
    {
        if (frame.w != next.w || frame.h != next.h || frame.x != next.x || frame.y != next.y ||
            frame.mask != next.mask || frame.w % 2 || frame.h < 6)
            return false;
        const size_t count = frame.pixels.size(), width = frame.w;
        std::vector<uint8_t> decoded;
        std::vector<size_t> ends;
        for (size_t i = 0; i < body.size();)
        {
            int op = int8_t(body[i++]);
            if (op == -128)
                continue;
            if (op < 0)
            {
                if (i == body.size())
                    return false;
                decoded.insert(decoded.end(), 1 - op, body[i++]);
            }
            else
            {
                if (i + op + 1 > body.size())
                {
                    if (i == body.size())
                        break; // alignment byte
                    return false;
                }
                decoded.insert(decoded.end(), body.begin() + i, body.begin() + i + op + 1);
                i += op + 1;
            }
            if (decoded.size() > count + 128)
                return false;
            ends.push_back(decoded.size());
        }
        if (decoded.size() <= count)
            return false;
        size_t extra = decoded.size() - count;
        auto boundary = [&](size_t offset) { return std::binary_search(ends.begin(), ends.end(), offset); };
        size_t first = 0, after = count;
        while (first < count && boundary(first + width))
            first += width;
        while (after > width && boundary(after - width + extra))
            after -= width;
        if (!first || after <= first || after - first > 2 * width || count - after < 3 * width)
            return false;
        std::copy(next.pixels.begin() + first, next.pixels.begin() + after, frame.pixels.begin() + first);
        std::copy(decoded.begin() + after + extra, decoded.end(), frame.pixels.begin() + after);
        return unsigned((after - first) / width);
    }
    explicit Image(Bytes b)
    {
        bool planar = str(slice(b, 8, 4)) == "ILBM";
        Bytes header;
        int remap = 0;
        size_t memory = 0;
        Bytes damaged;
        for (size_t p = 12; p + 8 <= b.size();)
        {
            auto tag = str(slice(b, p, 4));
            if (tag == "RMPD" && p + 10 == b.size() && big(b, p + 4) == 0x20000)
                break;
            auto d = slice(b, p + 8, big(b, p + 4));
            p += 8 + d.size() + (d.size() % 2);
            if (tag == "RMPD")
                remap = be(d, 0);
            if (tag == "BMHD")
                header = slice(d, 0, 20);
            if (tag == "CMAP")
            {
                for (size_t i = 0; i < 256 && i * 3 + 2 < d.size(); ++i)
                    pal[i] = (d[i * 3] << 16) | (d[i * 3 + 1] << 8) | d[i * 3 + 2];
            }
            if (tag == "SEQU")
            {
                int n = be(d, 0);
                for (int j = 0; j < n; ++j)
                {
                    size_t a = 2 + 6 * j;
                    steps.push_back({be(d, a) & 1023, int16_t(be(d, a + 2)), int16_t(be(d, a + 4))});
                }
            }
            if (tag != "BODY")
                continue;
            Frame f;
            f.w = be(header, 0);
            f.h = be(header, 2);
            f.x = int16_t(be(header, 4));
            f.y = int16_t(be(header, 6));
            f.mask = be(header, 12);
            memory += size_t(f.w) * f.h;
            if (memory > 128 * 1024 * 1024 || !f.w || !f.h || header[10] > 1)
                throw std::runtime_error("invalid image dimensions or format");
            int row = planar ? ((f.w + 15) / 16) * 2 : ((f.w + 1) & ~1);
            int planes = planar ? header[8] : 1;
            if (planes > 8 || !planes)
                throw std::runtime_error("bad planes");
            size_t count = size_t(row) * f.h * planes;
            std::vector<uint8_t> raw;
            raw.reserve(count);
            if (!header[10])
            {
                auto r = slice(d, 0, count);
                raw.assign(r.begin(), r.end());
            }
            else
                for (size_t i = 0; i < d.size() && raw.size() < count;)
                {
                    int op = int8_t(d[i++]);
                    if (op == -128)
                        continue;
                    if (op < 0)
                        raw.insert(raw.end(), 1 - op, slice(d, i++, 1)[0]);
                    else
                    {
                        auto lit = slice(d, i, 1 + op);
                        i += lit.size();
                        raw.insert(raw.end(), lit.begin(), lit.end());
                    }
                }
            if (raw.size() < count)
                throw std::runtime_error("short bitmap run");
            bool overlong = raw.size() > count;
            if (raw.size() > count)
            {
                raw.resize(count);
                ++clipped;
            }
            if (!planar && row == f.w)
                f.pixels = std::move(raw);
            else
            {
                f.pixels.resize(size_t(f.w) * f.h);
                for (int y = 0; y < f.h; ++y)
                    for (int x = 0; x < f.w; ++x)
                    {
                        auto &c = f.pixels[y * f.w + x];
                        if (planar)
                        {
                            for (int k = 0; k < planes; k++)
                                c |= ((raw[(y * planes + k) * row + x / 8] >> (7 - x % 8)) & 1) << k;
                        }
                        else
                            c = raw[y * row + x];
                    }
            }
            if (!damaged.empty())
            {
                if (auto restored = recover(frames.back(), f, damaged))
                {
                    --clipped;
                    recoveredRows += restored;
                }
            }
            damaged = overlong && !planar && row == f.w ? d : Bytes{};
            frames.push_back(std::move(f));
        }
        if (frames.empty())
            throw std::runtime_error("empty bitmap");
        if (remap > 0 && remap < 256)
            for (int i = 0; i < 256 - remap; ++i)
                pal[i] = pal[i + remap];
        if (remap)
            for (auto &f : frames)
            {
                for (auto &c : f.pixels)
                    if (c >= remap)
                        c -= remap;
                if (f.mask >= remap)
                    f.mask -= remap;
            }
        if (steps.empty())
            for (auto &f : frames)
                steps.push_back({int(steps.size()), f.x, f.y});
        for (auto s : steps)
            if (size_t(s.id) >= frames.size())
                throw std::runtime_error("bad sequence");
    }
};
struct Sample
{
    std::map<int, size_t> markers;
    Sample() = default;
    int rate = 0;
    std::vector<uint8_t> pcm;
    explicit Sample(Bytes b)
    {
        int extended = 0;
        for (size_t p = u16(b, 20); p < b.size() && b[p];)
        {
            int type = b[p];
            size_t n = u32(b, p) >> 8;
            auto d = slice(b, p + 4, n);
            p += 4 + n;
            if (type == 4)
            {
                markers[u16(d, 0)] = pcm.size();
                continue;
            }
            if (type == 8)
            {
                extended = 256000000 / (65536 - u16(d, 0));
                continue;
            }
            if (type == 1)
            {
                auto h = slice(d, 0, 2);
                rate = extended ? extended : 1000000 / (256 - h[0]);
                extended = 0;
                if (h[1])
                    throw std::runtime_error("compressed voice");
                d = d.subspan(2);
            }
            else if (type == 9)
            {
                auto h = slice(d, 0, 12);
                rate = u32(h, 0);
                if (h[4] != 8 || h[5] != 1 || u16(h, 6))
                    throw std::runtime_error("invalid voice format");
                d = d.subspan(12);
            }
            else if (type != 2)
                continue;
            pcm.insert(pcm.end(), d.begin(), d.end());
        }
        if (rate < 4000 || rate > 96000 || pcm.empty())
            throw std::runtime_error("invalid sample");
    }
};
struct Disc
{
    MappedDisc data;
    std::map<std::string, Bytes> files;
    std::map<std::string, Image> images;
    std::map<std::string, Sample> samples;
    std::optional<PinTable> pinTable;
    explicit Disc(const std::filesystem::path &path) : data(path)
    {
        for (auto &file : iso_root(data.bytes(), true))
        {
            if (file.name.ends_with(".bag"))
                for (auto &e : bag(file.bytes))
                    files.emplace(e.name, e.bytes);
            if (file.name.ends_with(".mid") || file.name == "winjeep.exe")
                files.emplace(file.name, file.bytes);
        }
    }
    Disc(const Disc &) = delete;
    Image &image(const std::string &name)
    {
        return images.try_emplace(name, files.at(name)).first->second;
    }
    // A JEEP file range is one timeline spanning multiple numbered bitmaps.
    // Cache it separately so a later reference to the first file stays static.
    Image &animation(const std::string &first, const std::string &range)
    {
        if (range.empty())
            return image(first);
        if (auto cached = images.find(range); cached != images.end())
            return cached->second;
        Image combined = image(first);
        auto pattern = range.substr(4);
        auto star = pattern.find('*');
        for (int c = range[0] + 1; c <= range[2]; ++c)
        {
            pattern.at(star) = char(c);
            const auto &next = image(pattern);
            if (combined.pal != next.pal)
                throw std::runtime_error("inconsistent animation palette");
            int base = int(combined.frames.size());
            combined.frames.insert(combined.frames.end(), next.frames.begin(), next.frames.end());
            for (auto step : next.steps)
                combined.steps.push_back({base + step.id, step.x, step.y});
        }
        return images.emplace(range, std::move(combined)).first->second;
    }
    Sample &sound(const std::string &name)
    {
        return samples.try_emplace(name, files.at(name)).first->second;
    }
    int verify()
    {
        int errors = 0, pictures = 0, frames = 0, steps = 0, voices = 0, scripts = 0, clipped = 0;
        unsigned recoveredRows = 0;
        for (auto &[name, b] : files)
            try
            {
                if (name.ends_with(".mbm") || name.ends_with(".bbm") || name.ends_with(".lbm"))
                {
                    Image img(b);
                    ++pictures;
                    frames += int(img.frames.size());
                    steps += int(img.steps.size());
                    clipped += img.clipped;
                    recoveredRows += img.recoveredRows;
                }
                if (name.ends_with(".voc") || name.ends_with(".vocv"))
                {
                    Sample s(b);
                    ++voices;
                }
                if (name.ends_with(".sct"))
                    ++scripts;
            }
            catch (std::exception &e)
            {
                if (++errors < 10)
                    std::cerr << name << ": " << e.what() << "\n";
            }
        std::cout << "{\"images\":" << pictures << ",\"frames\":" << frames << ",\"steps\":" << steps
                  << ",\"voices\":" << voices << ",\"scripts\":" << scripts << ",\"clipped\":" << clipped
                  << ",\"recoveredRows\":" << recoveredRows << ",\"errors\":" << errors << "}\n";
        return errors ? 1 : 0;
    }
};
} // namespace jeep
