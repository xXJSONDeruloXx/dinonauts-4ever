#pragma once
#include "media.hpp"
#include <cmath>
#include <ctime>
#include <functional>
#include <numeric>
#include <random>
namespace jeep
{
using Play = std::function<void(const Sample &)>;
struct Activity
{
    std::string name;
    int since = 0, last = 0, press = 0;
    std::mt19937 rng{1995};
    int grid = 2, choice = 0, selected = -1, hint = 0, solved = -1;
    std::array<int, 16> tiles{};
    int animal = 0, side = 0, level = 0, dir = 0, previousDir = 0, turn = 0;
    int instrument = 0, note = -1, book = -1;
    bool recording = false;
    struct Note
    {
        int start, tone, voice;
    };
    std::vector<Note> recordingData;
    std::vector<Note> song;
    bool bookPlayback = false;
    int recordStart = 0, replay = -1;
    size_t nextNote = 0;
    std::map<int, Sample> tones;
    std::vector<int> slides;
    int slideshow = -1, slideSpeed = 3, track = 0;
    bool stopped = false;
    int minutes = 0, clockStart = 0, alarm = 0;
    int crane = 0, held = -1, blueprint = 0, explosion = -1000;
    static constexpr int supply[] = {6, 3, 1, 5, 2, 4};
    std::array<std::vector<int>, 9> stacks;
    double px = 0, py = 0, vx = 0, vy = 0;
    int shots = 5, score = 0, object = -1;
    bool firing = false;
    struct Bumper
    {
        std::string id;
        int x, y;
    };
    std::vector<Bumper> bumpers;
    void scramble()
    {
        selected = solved = -1;
        std::iota(tiles.begin(), tiles.end(), 0);
        std::shuffle(tiles.begin(), tiles.begin() + grid * grid, rng);
        if (std::is_sorted(tiles.begin(), tiles.begin() + grid * grid))
            std::swap(tiles[0], tiles[1]);
    }
    std::string enter(const std::string &app, int now)
    {
        name = app.substr(0, app.find('.'));
        since = last = press = clockStart = now;
        if (name == "puzzle")
        {
            scramble();
            return "puzzle6.lbm";
        }
        if (name == "xxxclock")
        {
            auto t = std::time(nullptr);
            auto tm = *std::localtime(&t);
            minutes = tm.tm_hour * 60 + tm.tm_min;
            return "clock1.lbm";
        }
        if (name == "crane")
        {
            return "crane1.lbm";
        }
        if (name == "pinball")
            bumpers = {{"1a", 246, 323}, {"1b", 493, 142}, {"1c", 496, 222}, {"1d", 549, 103}, {"1f", 562, 256},
                       {"1g", 497, 303}, {"2d", 384, 194}, {"2d", 82, 264},  {"4a", 23, 181},  {"4b", 77, 121},
                       {"4c", 160, 117}, {"4d", 22, 98},   {"5", 562, 178}};
        if (name == "music")
            return "keyboard.lbm";
        return name + ".lbm";
    }
    static void sound(Disc &d, const Play &play, const std::string &id)
    {
        if (play && d.files.contains(id + ".voc"))
            play(d.sound(id + ".voc"));
    }
    void keyDown(Disc &d, const Play &play, int tone, int voice, int time)
    {
        note = tone;
        press = time;
        if (!play)
            return;
        auto &s = d.sound(std::array<std::string, 3>{"gt.voc", "dr.voc", "tr.voc"}[voice]);
        auto it = s.markers.find(60 + tone);
        if (it == s.markers.end())
            return;
        auto &out = tones[voice * 32 + tone];
        if (out.pcm.empty())
        {
            out.rate = s.rate;
            size_t end = std::next(it) == s.markers.end() ? s.pcm.size() : std::next(it)->second;
            if (end > it->second)
                out.pcm.assign(s.pcm.begin() + it->second, s.pcm.begin() + end);
        }
        if (!out.pcm.empty())
            play(out);
    }
    int clockMinutes(int now) const
    {
        return (minutes + (stopped ? 0 : (now - clockStart) / 60000) + 1440) % 1440;
    }
    int click(Disc &d, const Play &play, int x, int y, int now)
    {
        auto in = [&](int a, int b, int w, int h) { return x >= a && x < a + w && y >= b && y < b + h; };
        if (slideshow >= 0)
        {
            slideshow = -1;
            return 0;
        }
        bool high = name == "music" || name == "pinball";
        if (high ? y < 110 : y >= 400)
        {
            if (x < 72)
                return -1;
            if (x >= 570)
                return 1;
        }
        press = now;
        if (name == "puzzle")
        {
            if (in(90, 40, 62, 244))
            {
                grid = 2 + std::min(2, (y - 40) / 90);
                scramble();
                sound(d, play, "scramble");
            }
            if (in(495, 40, 100, 100))
            {
                choice = (choice + 1) % 3;
                scramble();
                sound(d, play, "popup");
            }
            if (in(495, 215, 70, 70))
            {
                hint = now + 2000;
                sound(d, play, "hint");
            }
            if (in(170, 8, 304, 300) && solved < 0)
            {
                int i = (x - 170) * grid / 304 + grid * ((y - 8) * grid / 300);
                if (selected < 0)
                {
                    selected = i;
                    sound(d, play, "popup");
                }
                else
                {
                    std::swap(tiles[i], tiles[selected]);
                    selected = -1;
                    sound(d, play, "xchng");
                    if (std::is_sorted(tiles.begin(), tiles.begin() + grid * grid))
                    {
                        solved = now;
                        sound(d, play, "botlaff");
                    }
                }
            }
        }
        else if (name == "scaler")
        {
            if (in(160, 410, 320, 65))
            {
                animal = (x - 160) / 80;
                level = 0;
                sound(d, play, "dinoface");
            }
            if (in(227, 255, 180, 90))
            {
                side = x < 318 ? 0 : 1;
                level = std::clamp(level + (side ? 1 : -1), -3, 3);
                sound(d, play, "grwshrnk");
            }
        }
        else if (name == "turvy")
        {
            if (in(200, 250, 225, 70))
            {
                animal = x > 320;
                turn = 0;
                previousDir = dir;
            }
            if (in(272, 173, 98, 99))
            {
                previousDir = dir;
                turn = now;
                dir = std::abs(x - 320) > std::abs(y - 222) ? (x > 320 ? 1 : 3) : (y > 222 ? 2 : 0);
                sound(d, play, dir % 2 ? "left_rt" : dir ? "falldown" : "fallup");
            }
        }
        else if (name == "music")
        {
            if (y < 165)
            {
                instrument = x < 265 ? 0 : x < 380 ? 2 : 1;
                book = -1;
            }
            else if (y >= 308 && x >= 12 && x < 628)
            {
                int k = (x - 12) / 44;
                constexpr int scale[] = {0, 2, 4, 5, 7, 9, 11};
                int tone = 12 * (k / 7) + scale[k % 7];
                if (y < 418)
                    for (int j = 1; j < 14; ++j)
                        if (j % 7 && j % 7 != 3 && std::abs(x - (12 + 44 * j)) < 12)
                            tone = 12 * (j / 7) + scale[j % 7] - 1;
                if (recording && recordingData.size() < 4096)
                    recordingData.push_back({now - recordStart, tone, instrument});
                keyDown(d, play, tone, instrument, now);
            }
            else if (in(508, 177, 127, 48))
            {
                recording = !recording;
                replay = -1;
                if (recording)
                {
                    recordingData.clear();
                    recordStart = now;
                }
                sound(d, play, "recbuttn");
            }
            else if (in(510, 225, 118, 68))
            {
                recording = false;
                replay = now;
                nextNote = 0;
                bookPlayback = false;
            }
            else if (in(15, 176, 95, 105))
            {
                recording = false;
                replay = -1;
                book = -1;
                sound(d, play, "stop");
            }
            else if (in(208, 160, 225, 145))
            {
                const char *titles[] = {"auldlng", "blmndwn", "farmdll", "clmntne", "hmsweet", "homerng", "oldgrmr",
                                        "oldmacd", "oldsmky", "skiplou", "osusan",  "thsoldm", "twinkle", "babablk",
                                        "mulbrry", "jllygdf", "lacucrh", "gdntlds", "marylamb"};
                book = book < 0 ? 0 : (book + (x < 313 ? 18 : 1)) % 19;
                auto b = d.files.at(std::string(titles[book]) + ".mus");
                song.clear();
                for (size_t i = 0; i + 4 <= b.size() && u32(b, i) != 0xffffffffu; i += 4)
                {
                    if (b[i + 3] >= 60 && b[i + 3] < 84)
                        song.push_back({int(u16(b, i)) * 31, b[i + 3] - 60, instrument});
                }
                bookPlayback = true;
                recording = false;
                replay = now + 400;
                nextNote = 0;
                sound(d, play, "bookopen");
            }
        }
        else if (name == "slides")
        {
            if (y < 180 && slides.size() < 6)
            {
                int n = (y < 95 ? 0 : 6) + std::clamp((x - (y < 95 ? 10 : 56)) / 93, 0, 5);
                slides.push_back(n);
                sound(d, play, "popup");
            }
            else if (in(75, 215, 556, 84))
            {
                int i = (x - 75) / 93;
                if (i < int(slides.size()))
                    slides.erase(slides.begin() + i);
                sound(d, play, "popdown");
            }
            else if (in(119, 305, 336, 68))
            {
                track = (track + 1) % 6;
                sound(d, play, "numchng");
            }
            else if (in(465, 350, 90, 88) && !slides.empty())
            {
                slideshow = now;
                sound(d, play, "clapper");
            }
            else if (in(140, 416, 300, 64))
            {
                slideSpeed = std::clamp((x - 140) / 60, 0, 4);
                sound(d, play, "up" + std::to_string(slideSpeed + 1));
            }
        }
        else if (name == "xxxclock")
        {
            int value = clockMinutes(now);
            if (in(201, 341, 58, 68) || in(382, 341, 58, 68))
            {
                minutes = (value + (x < 300 ? 1435 : 5)) % 1440;
                clockStart = now;
                sound(d, play, "ratchet");
            }
            else if (in(280, 350, 80, 56))
            {
                minutes = value;
                clockStart = now;
                stopped = !stopped;
            }
            else if (in(280, 410, 90, 65))
            {
                alarm = (alarm + 1) % 4;
                sound(d, play, std::array<std::string, 4>{"numchng", "alarmclk", "alrmmus", "alrmbuzz"}[alarm]);
            }
            else if (in(190, 75, 260, 265))
            {
                double angle = std::atan2(double(x - 320), double(216 - y));
                minutes = value - value % 60 + (int(std::round(angle * 30 / 3.14159265)) + 60) % 60;
                clockStart = now;
                sound(d, play, "ratchet");
            }
            else
                sound(d, play, "dinoface");
        }
        else if (name == "crane")
        {
            if (in(565, 341, 75, 56))
            {
                stacks = {};
                explosion = now;
                held = -1;
                sound(d, play, "explode");
            }
            else if (in(358, 350, 200, 125))
            {
                blueprint = (blueprint + 1) % 13;
                sound(d, play, "numchng");
            }
            else if (in(110, 360, 166, 60))
            {
                crane = std::clamp(crane + (x < 193 ? -1 : 1), 0, 14);
                sound(d, play, "cranert");
            }
            else if (in(150, 417, 92, 57) || y < 345)
            {
                if (y < 345)
                    crane = std::clamp((x - 20) / 40, 0, 14);
                if (crane < 6)
                {
                    held = held < 0 ? supply[crane] : -1;
                    sound(d, play, "popup");
                }
                else if (auto &column = stacks[crane - 6]; held >= 0 && column.size() < 7)
                {
                    column.push_back(held);
                    held = -1;
                    sound(d, play, "thump");
                }
                else if (held < 0 && !column.empty())
                {
                    held = column.back();
                    column.pop_back();
                    sound(d, play, "popup");
                }
            }
        }
        else if (name == "pinball")
        {
            if (in(485, 415, 155, 60) && !firing)
            {
                if (shots == 0)
                {
                    score = 0;
                    shots = 5;
                }
                shots--;
                firing = true;
                px = 452;
                py = 368;
                vx = 0;
                vy = -520;
                last = now;
                sound(d, play, "loader");
            }
            else if (!firing)
            {
                if (object >= 0)
                {
                    auto &b = bumpers[object];
                    b.x = std::clamp(x - 28, 0, 580);
                    b.y = std::clamp(y - 28, 0, 380);
                    object = -1;
                }
                else
                    for (int i = 0; i < int(bumpers.size()); i++)
                    {
                        auto &b = bumpers[i];
                        auto &f = d.image("bumpr" + b.id + ".mbm").frames.front();
                        if (in(b.x, b.y, f.w, f.h))
                        {
                            object = i;
                            break;
                        }
                    }
            }
            else if (y > 330)
            {
                vy = -400;
                vx = x < 320 ? 120 : -120;
                sound(d, play, "flipper");
            }
        }
        return 0;
    }
    void tick(Disc &d, const Play &play, int now)
    {
        if (replay >= 0)
        {
            auto &notes = bookPlayback ? song : recordingData;
            while (nextNote < notes.size() && notes[nextNote].start <= now - replay)
            {
                auto n = notes[nextNote++];
                keyDown(d, play, n.tone, n.voice, now);
            }
            if (nextNote == notes.size())
                replay = -1;
        }
        if (slideshow >= 0 && (now - slideshow) >= int(slides.size()) * (6000 - slideSpeed * 1000))
            slideshow = -1;
        while (firing && last + 5 <= now)
        {
            last += 5;
            vy += 1.2;
            px += vx * .005;
            py += vy * .005;
            if (px > 432 && py < 105)
            {
                px = 428;
                vx = -270;
                vy = -185;
            }
            if (px < 171)
            {
                px = 171;
                vx = std::abs(vx);
            }
            if (px > 429 && vx > 0)
            {
                px = 429;
                vx = -vx;
            }
            if (py < 22)
            {
                py = 22;
                vy = std::abs(vy);
            }
            if (py > 435)
            {
                firing = false;
                break;
            }
            for (auto &b : bumpers)
            {
                if (b.x < 145 || b.x > 440)
                    continue;
                auto &f = d.image("bumpr" + b.id + ".mbm").frames.front();
                double dx = px - b.x - f.w * .5, dy = py - b.y - f.h * .5, len = std::hypot(dx, dy);
                if (len < 1 || len > 12 + std::min(f.w, f.h) * .5)
                    continue;
                double dot = (vx * dx + vy * dy) / len;
                if (dot >= 0)
                    continue;
                vx -= 2 * dot * dx / len;
                vy -= 2 * dot * dy / len;
                score += 110;
                sound(d, play, "bmpnojet");
            }
        }
    }
    void draw(Disc &d, std::vector<uint32_t> &rgb, int now);
};
} // namespace jeep
