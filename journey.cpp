#include "session.hpp"
using namespace jeep;
int main(int argc, char **argv)
try
{
    bool branches = argc == 3 && std::string(argv[2]) == "--branches";
    if (argc != 2 && !branches)
        return 2;
    Disc d(argv[1]);
    Engine e(d);
    Session session{0};
    std::set<int> visited;
    std::set<int> entered;
    e.onEnter = [&](int page) { entered.insert(page); };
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
    if (branches)
    {
        click(168, 250);
        wait(240000);
        require(11);
        click(31, 449);
        require(3);
    }
    click(446, 350);
    require(11);
    click(595, 445);
    require(13);
    if (branches)
    {
        click(554, 223);
        require(12);
        click(122, 255);
        require(133);
        click(30, 450);
        require(12);
        for (auto [x, y, id] : std::array<std::array<int, 3>, 8>{{{122, 255, 133},
                                                                  {505, 380, 135},
                                                                  {105, 340, 137},
                                                                  {115, 205, 139},
                                                                  {117, 380, 141},
                                                                  {500, 340, 143},
                                                                  {505, 200, 145},
                                                                  {505, 245, 147}}})
        {
            click(x, y);
            require(id);
            click(600, id == 135 || id == 139 ? 65 : 450);
            require(12);
        }
        click(600, 449);
        require(13);
    }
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
                if (branches)
                {
                    click(600, 450);
                    require(20);
                    click(31, 449);
                    require(19);
                }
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
                        if (cx == 55 || cx == 568)
                        {
                            auto pointer = e.pointerAt(320, 240);
                            if (!pointer || !pointer->bitmap.starts_with("cubicon/"))
                                throw std::runtime_error("missing repair cursor " + std::to_string(cx));
                            e.render();
                            auto old = e.rgb;
                            e.render(320, 240);
                            if (e.rgb == old)
                                throw std::runtime_error("invisible repair cursor");
                        }
                    }
                }
                if (!e.global.contains("gmachok"))
                {
                    for (auto &flag : e.local)
                        std::cerr << flag << " ";
                    throw std::runtime_error("Cubicon repair did not complete");
                }
            }
            if (branches && p == 23)
            {
                for (int x : {495, 127})
                {
                    click(x, 195);
                    require(x == 495 ? 24 : 26);
                    click(31, 449);
                    require(23);
                }
            }
            if (branches && p == 74)
            {
                for (int target : {63, 64, 65, 66, 67, 68})
                {
                    if (target < 67)
                    {
                        click(167, 201);
                        require(74);
                        click(std::array<int, 4>{117, 377, 247, 507}[target - 63], 178);
                    }
                    else
                        click(target == 67 ? 314 : 461, 201);
                    require(target);
                    for (auto [x, y, speed] : std::array<std::array<int, 3>, 4>{
                             {{420, 375, -8}, {420, 430, -1}, {530, 375, 8}, {530, 430, 1}}})
                    {
                        session.send(e, x, y);
                        ++clicks;
                        wait(3000);
                        require(target);
                        if (e.playbackSpeed != speed)
                            throw std::runtime_error("transport control on " + e.pages[target]);
                    }
                    click(475, 405);
                    if (!e.local.contains("stop"))
                        throw std::runtime_error("playback stop");
                    click(600, 449);
                    require(74);
                }
            }
            if (branches && p == 99)
            {
                click(314, 377);
                require(103);
                click(316, 252);
                require(99);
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
    if (branches)
        for (int i = 0; i < int(e.pages.size()); ++i)
            // The unused redirect between the time viewer and Chronos is
            // explicitly bypassed by both adjacent pages on this edition.
            if (i != 69 && !entered.contains(i))
                throw std::runtime_error("untested " + std::to_string(i) + " " + e.pages[i]);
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
    std::cout << "{\"pages\":" << visited.size() << ",\"entered\":" << entered.size() << ",\"clicks\":" << clicks
              << ",\"audio\":" << voices << ",\"music\":" << music << ",\"unresolved\":" << e.missing.size() << "}\n";
    return e.missing.empty() ? 0 : 1;
}
catch (std::exception &ex)
{
    std::cerr << ex.what() << "\n";
    return 1;
}
