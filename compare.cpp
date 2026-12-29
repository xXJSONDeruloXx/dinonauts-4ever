#include "engine.hpp"
#include <iomanip>

using namespace jeep;
namespace fs = std::filesystem;

// jeep.exe writes top-down, 32-bit BI_RGB captures named by elapsed milliseconds.
static std::vector<unsigned> reference(const fs::path &file)
{
    unsigned char h[54]{};
    std::ifstream in(file, std::ios::binary);
    auto word = [&](int i) { return unsigned(h[i]) | (unsigned(h[i + 1]) << 8); };
    auto dword = [&](int i) { return word(i) | (word(i + 2) << 16); };
    std::vector<unsigned> ref(640 * 480);
    if (!in.read((char *)h, sizeof h) || word(0) != 0x4d42 || dword(10) != 54 || dword(14) != 40 || dword(18) != 640 ||
        dword(22) != unsigned(-480) || word(26) != 1 || word(28) != 32 || dword(30) != 0 ||
        !in.read((char *)ref.data(), ref.size() * 4))
        throw std::runtime_error("invalid capture " + file.string());
    for (auto &pixel : ref)
        pixel &= 0xffffff;
    if (std::count(ref.begin(), ref.end(), 0u) > int(ref.size()) - 500)
        throw std::runtime_error("blank capture " + file.string());
    return ref;
}

int main(int argc, char **argv)
try
{
    if (argc != 3)
    {
        std::cerr << "usage: jeep-compare disc.iso capture-directory\n";
        return 2;
    }
    Disc d(argv[1]);
    auto pages = Engine(d).pages;
    std::set<std::string> seen;
    int failures = 0;
    std::cout << "slot,scene,reference_ms,native_ms,equal_pixels,total_pixels,percent\n";
    for (int id = 0; id < int(pages.size()); id++)
    {
        auto name = pages[id];
        if (!name.ends_with(".sct") || name.ends_with("gotomap.sct") || name.ends_with("gotoact.sct") ||
            !seen.insert(name).second)
            continue;
        try
        {
            auto dir = fs::path(argv[2]) / std::to_string(id);
            int ms = 0;
            fs::path path;
            for (auto &f : fs::directory_iterator(dir))
            {
                if (f.path().extension() != ".bmp")
                    continue;
                int time = std::stoi(f.path().stem().string());
                if (time > ms)
                {
                    ms = time;
                    path = f.path();
                }
            }
            if (ms < 2000)
                throw std::runtime_error("no settled capture");
            auto ref = reference(path);
            Engine e(d);
            e.load(id);
            int best = -1, when = 0;
            for (int m = 0; m <= 4500; m += 100)
            {
                e.tick(m);
                if (e.page != id)
                    break;
                e.render();
                int same = 0;
                for (size_t j = 0; j < ref.size(); ++j)
                    if (ref[j] == e.rgb[j])
                        ++same;
                if (same > best)
                {
                    best = same;
                    when = m;
                }
            }
            if (best < 0)
                throw std::runtime_error("no native frame");
            std::cout << id << "," << name << "," << ms << "," << when << "," << best << "," << ref.size() << ","
                      << std::fixed << std::setprecision(3) << 100. * best / ref.size() << "\n";
        }
        catch (std::exception &err)
        {
            ++failures;
            std::cerr << id << " " << err.what() << "\n";
        }
    }
    return failures || seen.empty() ? 1 : 0;
}
catch (std::exception &err)
{
    std::cerr << err.what() << "\n";
    return 1;
}
