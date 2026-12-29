#include "session.hpp"
using namespace jeep;
int main(int argc, char **argv)
try
{
    if (argc != 2)
        return 2;
    Disc d(argv[1]);
    Engine e(d);
    Session session{0};
    std::set<int> visited;
    int music = 0, voices = 0, clicks = 0;
    e.play = [&](const Sample &s) {
        if (s.pcm.empty())
            throw std::runtime_error("empty audio");
        ++voices;
    };
    auto wait = [&](int duration) {
        int target = e.now + duration;
        while (e.now < target)
        {
            e.tick(std::min(e.now + 500, target));
            if (visited.insert(e.page).second)
            {
                e.render();
                if (!e.music.empty())
                {
                    if (!d.files.contains(e.music))
                        throw std::runtime_error("missing music " + e.music);
                    ++music;
                }
            }
        }
    };
    auto click = [&](int x, int y) {
        ++clicks;
        session.send(e, x, y);
        wait(90000);
    };
    auto require = [&](int p) {
        if (e.page != p)
            throw std::runtime_error("expected page " + std::to_string(p) + ", reached " + e.pages.at(e.page));
    };
    e.load(0);
    wait(45000);
    require(2);
    click(446, 446);
    require(3);
    click(446, 350);
    require(11);
    click(595, 445);
    require(13);
    click(595, 445);
    require(14);
    struct Route
    {
        int x, y, first, activity;
    };
    for (auto path : std::array<Route, 8>{{{452, 404, 15, 29},
                                           {588, 364, 31, 39},
                                           {536, 216, 41, 52},
                                           {77, 246, 54, 61},
                                           {84, 76, 70, 78},
                                           {184, 136, 80, 91},
                                           {162, 390, 93, 112},
                                           {452, 52, 114, 124}}})
    {
        click(path.x, path.y);
        require(path.first);
        for (int i = 0; e.page != path.activity && i < 30; ++i)
        {
            int p = e.page;
            if (p == 19)
            {
                // Tool, part and socket clicks on the repair screen.
                for (auto [ty, py, x, y] : std::array<std::array<int, 4>, 9>{{{36, 89, 323, 97},
                                                                              {36, 240, 464, 240},
                                                                              {82, 198, 244, 276},
                                                                              {138, 146, 398, 220},
                                                                              {190, 34, 391, 277},
                                                                              {190, 61, 262, 181},
                                                                              {260, 356, 247, 153},
                                                                              {260, 397, 301, 276},
                                                                              {360, 299, 200, 275}}})
                {
                    for (auto [cx, cy] : std::array<std::pair<int, int>, 3>{{{55, ty}, {568, py}, {x, y}}})
                    {
                        session.send(e, cx, cy);
                        ++clicks;
                        wait(2500);
                    }
                }
                if (!e.global.contains("gmachok"))
                {
                    for (auto &flag : e.local)
                        std::cerr << flag << " ";
                    throw std::runtime_error("Cubicon repair did not complete");
                }
            }
            if (p == 23)
                click(315, 200);
            else if (p == 57)
                click(155, 270);
            else if (p == 85)
                click(305, 142);
            else
                click(600, 450);
            if (p == e.page)
                throw std::runtime_error("stuck at " + e.pages.at(p));
        }
        require(path.activity);
        std::cout << "Reached " << e.pages.at(e.page) << " after " << clicks << " clicks\n";
        bool high = e.activity.name == "music" || e.activity.name == "pinball";
        click(600, high ? 65 : 450);
        if (e.page != 14)
            wait(120000);
        require(14);
    }
    if (!visited.contains(130))
        throw std::runtime_error("credits not reached");
    std::stringstream save;
    session.write(save, e);
    Engine replay(d);
    Session loaded{0};
    loaded.restore(save, replay);
    e.render();
    if (replay.rgb != e.rgb || replay.page != e.page || replay.global != e.global || replay.local != e.local ||
        replay.pageFlags != e.pageFlags)
        throw std::runtime_error("save replay diverged");
    for (auto &k : e.missing)
        std::cerr << "missing " << k << "\n";
    std::cout << "{\"pages\":" << visited.size() << ",\"clicks\":" << clicks << ",\"audio\":" << voices
              << ",\"music\":" << music << ",\"unresolved\":" << e.missing.size() << "}\n";
    return e.missing.empty() ? 0 : 1;
}
catch (std::exception &ex)
{
    std::cerr << ex.what() << "\n";
    return 1;
}
