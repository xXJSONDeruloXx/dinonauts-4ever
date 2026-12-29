#include "engine.hpp"
#ifdef _WIN32
#include "player.hpp"
#endif
#include <cstdio>
using namespace jeep;
void snapshot(Engine &e, const std::filesystem::path &out, int x = -1, int y = -1)
{
    e.render(x, y);
    std::ofstream f(out, std::ios::binary);
    f << "P6\n640 480\n255\n";
    for (auto c : e.rgb)
    {
        f.put(char(c >> 16));
        f.put(char(c >> 8));
        f.put(char(c));
    }
    if (!f)
        throw std::runtime_error("frame write failed");
}
int main(int argc, char **argv)
try
{
    if (argc < 2)
        return 2;
    jeep::Disc disc(argv[1]);
    if (argc > 2 && std::string(argv[2]) == "--verify")
        return disc.verify();
    Engine e(disc);
#ifdef _WIN32
    if (argc == 2 || std::string(argv[2]) == "--play")
    {
        int start = argc > 3 ? e.labels.at(key(argv[3])) : 0;
        return run(e, start);
    }
#endif
    if (argc > 2 && (std::string(argv[2]) == "--audit" || std::string(argv[2]) == "--exercise"))
    {
        bool deep = std::string(argv[2]) == "--exercise";
        int good = 0, bad = 0, apps = 0, actions = 0, voices = 0;
        e.play = [&](const auto &) { ++voices; };
        for (int i = 0; i < int(e.pages.size()); i++)
            try
            {
                if (e.pages[i].ends_with(".app"))
                    ++apps;
                e.global.clear();
                e.pageFlags.clear();
                e.page = -1;
                e.now = 0;
                e.load(i);
                if (!e.bg)
                    throw std::runtime_error("no background");
                e.tick(0);
                e.render();
                e.tick(4000);
                e.render();
                if (deep)
                {
                    e.tick(90000);
                    e.render();
                    std::vector<std::pair<int, int>> points;
                    if (e.page == i)
                        for (auto &g : e.groups)
                            if (g.enabled && !g.automatic && g.rect.w > 0 && g.rect.h > 0)
                                points.emplace_back(g.rect.x + g.rect.w / 2, g.rect.y + g.rect.h / 2);
                    if (e.pages[i].ends_with(".app"))
                        points = {{120, 150}, {195, 145}, {350, 224}, {140, 272},
                                  {360, 301}, {540, 433}, {205, 430}, {300, 330}};
                    for (auto [x, y] : points)
                    {
                        e.global.clear();
                        e.pageFlags.clear();
                        e.page = -1;
                        e.now = 0;
                        e.load(i);
                        e.tick(90000);
                        e.click(x, y);
                        e.tick(90400);
                        e.render();
                        e.tick(105000);
                        e.render();
                        ++actions;
                    }
                }
                ++good;
            }
            catch (std::exception &ex)
            {
                ++bad;
                std::cerr << e.pages[i] << " " << ex.what() << "\n";
            }
        std::cout << "{\"loaded\":" << good << ",\"failed\":" << bad << ",\"appSlots\":" << apps
                  << ",\"actions\":" << actions << ",\"voiceEvents\":" << voices
                  << ",\"unresolved\":" << e.missing.size() << "}\n";
        for (auto &s : e.missing)
            std::cerr << s << "\n";
        return bad || !e.missing.empty() ? 1 : 0;
    }
    if (argc < 3)
        return 2;
    std::string page = key(argv[2]);
    if (!e.labels.contains(page))
        throw std::runtime_error("unknown page");
    int firstEvent = 3;
    if (argc > 3 && std::string_view(argv[3]) == "--minute")
    {
        if (argc < 5)
            throw std::runtime_error("missing starting minute");
        std::string_view value(argv[4]);
        auto end = value.data() + value.size();
        auto result = std::from_chars(value.data(), end, e.localMinute);
        if (result.ec != std::errc{} || result.ptr != end || e.localMinute < 0 || e.localMinute >= 1440)
            throw std::runtime_error("starting minute must be in 0..1439");
        firstEvent = 5;
    }
    e.load(e.labels[page]);
    e.tick(0);
    for (int i = firstEvent; i < argc; ++i)
    {
        int ms = 0, x = 0, y = 0, hold = 0;
        int posAfter = 0;
        if (std::sscanf(argv[i], "%d@%d,%d:%n", &ms, &x, &y, &posAfter) == 3 && posAfter)
        {
            if (ms < e.now || ms > 3600000 || x < 0 || x >= 640 || y < 0 || y >= 480)
                throw std::runtime_error("invalid pointer capture");
            e.tick(ms);
            snapshot(e, argv[i] + posAfter, x, y);
        }
        else if (std::sscanf(argv[i], "%d,%d,%d,%d", &ms, &x, &y, &hold) >= 3)
        {
            if (ms < e.now || hold < 0 || hold > 3600000 || ms > 3600000 - hold)
                throw std::runtime_error("click time");
            e.tick(ms);
            int delay = e.activity.repeatDelay(x, y);
            e.click(x, y);
            if (delay)
                for (int t = ms + delay; t < ms + hold; t += delay)
                {
                    e.tick(t);
                    e.click(x, y);
                }
            ms += hold;
            if (hold)
                e.tick(ms);
        }
        else
        {
            auto token = std::string(argv[i]);
            auto pos = token.find(':');
            auto result = std::from_chars(token.data(), token.data() + token.size(), ms);
            if (result.ec != std::errc{} || size_t(result.ptr - token.data()) != pos)
                throw std::runtime_error("timestamp");
            if (ms < e.now || pos == token.npos)
                throw std::runtime_error("expected MS:FILE.ppm");
            e.tick(ms);
            snapshot(e, token.substr(pos + 1));
        }
        std::cout << "{\"ms\":" << ms << ",\"page\":" << e.page << ",\"sprites\":" << e.sprites.size()
                  << ",\"events\":" << e.events.size() << ",\"missing\":" << e.missing.size() << "}\n";
    }
    for (auto &s : e.missing)
        std::cerr << s << "\n";
    return 0;
}
catch (std::exception &e)
{
    std::cerr << e.what() << '\n';
    return 1;
}
