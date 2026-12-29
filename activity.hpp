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
    int grid = 1, choice = 0, selected = -1, hint = 0, solved = -1;
    std::array<int, 16> tiles{};
    int animal = 0, side = 0, level = 0, dir = 0, previousDir = 0, turn = -1;
    int scaleSound = -10000, scalePress = -10000;
    int repeatDelay(int x, int y) const
    {
        if (name == "crane" && x >= 110 && x < 276 && y >= 360 && y < 420)
            return 55;
        if (name == "scaler" && y >= 280 && y < 332 && ((x >= 238 && x < 287) || (x >= 340 && x < 397)))
            return 110;
        return 0;
    }
    int instrument = 0, note = -1, book = -1;
    int noteVoice = 0, noteTime = 0;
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
    int slideshow = -1, slideSpeed = 0, track = 5;
    int slideDuration() const
    {
        return 6000 - slideSpeed * 1000;
    }
    int clockDirection = 0, dial = 0, face = 0;
    bool clockStopped = false;
    int minutes = 0, clockStart = 0, alarm = 0;
    int crane = 0, held = -1, blueprint = 0, explosion = -1000;
    int craneX = 20, craneMotion = -1000, joystick = 1;
    int dropColumn = -1, dropTime = -1000, pickupTime = -1000;
    int dispenser = -1, refillStart = -1000;
    static int columnX(int column)
    {
        return column < 6 ? 20 + column * 40 : 280 + (column - 6) * 20;
    }
    static int nearestColumn(int x)
    {
        int result = 0;
        for (int i = 1; i < 23; ++i)
            if (std::abs(x - columnX(i)) < std::abs(x - columnX(result)))
                result = i;
        return result;
    }
    static constexpr int supply[] = {6, 3, 1, 5, 2, 4};
    struct Block
    {
        int column, row, shape;
    };
    std::vector<Block> blocks;
    int stackHeight(int col) const
    {
        int height = 0;
        for (auto &block : blocks)
            if (std::abs(col - block.column) < 2)
                height = std::max(height, block.row + 1);
        return height;
    }
    double px = 0, py = 0, vx = 0, vy = 0;
    int shots = 5, score = 0, object = -1;
    bool firing = false, launching = false;
    int launchTime = -2000, flipTime = -2000, railScoreTime = -2000;
    struct Bumper
    {
        std::string id;
        int x, y;
        int flash = -1;
    };
    std::vector<Bumper> bumpers;
    void scramble()
    {
        hint = 0;
        selected = solved = -1;
        std::iota(tiles.begin(), tiles.end(), 0);
        if (grid == 1)
            return;
        std::shuffle(tiles.begin(), tiles.begin() + grid * grid, rng);
        if (std::is_sorted(tiles.begin(), tiles.begin() + grid * grid))
            std::swap(tiles[0], tiles[1]);
    }
    std::string enter(const std::string &app, int now, int localMinute = 0)
    {
        name = app.substr(0, app.find('.'));
        since = last = press = clockStart = now;
        if (name == "turvy")
        {
            previousDir = 2;
            turn = now;
        }
        if (name == "puzzle")
        {
            scramble();
            return "puzzle6.lbm";
        }
        if (name == "xxxclock")
        {
            minutes = (localMinute + now / 60000) % 1440;
            return "clock1.lbm";
        }
        if (name == "crane")
        {
            return "crane1.lbm";
        }
        if (name == "pinball")
            bumpers = {{"1a", 246, 323}, {"1b", 493, 142}, {"1c", 496, 222}, {"1d", 549, 103}, {"1f", 562, 256},
                       {"1g", 497, 303}, {"2d", 384, 194}, {"2d", 82, 264},  {"4a", 23, 181},  {"4b", 77, 121},
                       {"4c", 160, 117}, {"4d", 22, 98},   {"5", 562, 178},  {"1h", 571, 343}};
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
        noteVoice = voice;
        noteTime = time;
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
        int elapsed = now - clockStart;
        int delta = clockDirection ? clockDirection * (elapsed / 55) : clockStopped ? 0 : elapsed / 60000;
        return ((minutes + delta) % 1440 + 1440) % 1440;
    }
    int click(Disc &d, const Play &play, int x, int y, int now)
    {
        auto in = [&](int a, int b, int w, int h) { return x >= a && x < a + w && y >= b && y < b + h; };
        if (slideshow >= 0)
        {
            if (in(565, 397, 75, 75))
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
                grid = 1;
                scramble();
                sound(d, play, "popup");
            }
            if (in(495, 215, 70, 70))
            {
                hint = now + 2000;
                sound(d, play, "hint");
            }
            if (grid > 1 && in(170, 7, 300, 300) && solved < 0)
            {
                int i = (x - 170) * grid / 300 + grid * ((y - 7) * grid / 300);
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
                sound(d, play, "dinoface");
            }
            if (repeatDelay(x, y))
            {
                side = x < 318 ? 0 : 1;
                int previous = level;
                level = std::clamp(level + (side ? 1 : -1), 0, 100);
                scalePress = now;
                if (previous != level && now >= scaleSound)
                {
                    auto &effect = d.sound("grwshrnk.voc");
                    scaleSound = now + int(effect.pcm.size() * 1000 / effect.rate);
                    if (play)
                        play(effect);
                }
            }
        }
        else if (name == "turvy")
        {
            if (in(216, 247, 62, 66) || in(357, 247, 65, 66))
            {
                animal = x > 320;
                turn = -1;
                previousDir = dir;
            }
            else if (in(280, 210, 27, 29) || in(335, 209, 27, 29) || in(306, 183, 29, 27) || in(306, 240, 29, 27))
            {
                int next = x < 306 ? 3 : x >= 335 ? 1 : y < 222 ? 0 : 2;
                if (next == dir)
                    return 0;
                previousDir = dir;
                turn = now;
                dir = next;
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
            if ((in(13, 28, 545, 60) || in(62, 109, 545, 60)) && slides.size() < 6)
            {
                int u = x - (y < 95 ? 13 : 62);
                int n = (y < 95 ? 0 : 6) + u / 93;
                if (u % 93 < 80 && std::find(slides.begin(), slides.end(), n) == slides.end())
                {
                    slides.push_back(n);
                    sound(d, play, "popup");
                }
            }
            else if (in(75, 215, 556, 84))
            {
                int i = (x - 75) / 93;
                if (i < int(slides.size()))
                    slides.erase(slides.begin() + i);
                sound(d, play, "popdown");
            }
            else if (in(127, 314, 71, 51))
            {
                track = (track + 1) % 6;
                sound(d, play, "numchng");
            }
            else if (in(465, 350, 90, 88) && !slides.empty())
            {
                slideshow = now;
                sound(d, play, "clapper");
            }
            else if (in(151, 373, 283, 91))
            {
                slideSpeed = std::clamp(slideSpeed + (x < 292 ? -1 : 1), 0, 4);
                sound(d, play, "up" + std::to_string(slideSpeed + 1));
            }
        }
        else if (name == "xxxclock")
        {
            int value = clockMinutes(now);
            if (in(201, 341, 58, 68) || in(382, 341, 58, 68))
            {
                minutes = value;
                clockDirection = x < 300 ? -1 : 1;
                clockStopped = false;
                clockStart = now;
                sound(d, play, "ratchet");
            }
            else if (in(280, 350, 80, 56))
            {
                minutes = value;
                clockStart = now;
                clockDirection = 0;
                clockStopped = true;
            }
            else if (in(190, 420, 80, 40))
            {
                dial = 1 + (x - 190) * 3 / 80;
                sound(d, play, "numchng");
            }
            else if (in(390, 410, 75, 58))
            {
                face = (face + 1) % 4;
                sound(d, play, "numchng");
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
                blocks.clear();
                explosion = now;
                dropColumn = -1;
                held = -1;
                sound(d, play, "explode");
            }
            else if (in(358, 348, 32, 34) || in(534, 348, 32, 34))
            {
                blueprint = (blueprint + (x < 400 ? 12 : 1)) % 13;
                sound(d, play, "numchng");
            }
            else if (in(110, 360, 166, 60))
            {
                joystick = x < 193 ? 0 : 2;
                craneX = std::clamp(craneX + (joystick - 1) * 4, 20, columnX(22));
                crane = nearestColumn(craneX);
                if (now - craneMotion > 100)
                    sound(d, play, "cranert");
                craneMotion = now;
            }
            else if (in(150, 420, 92, 54))
            {
                craneX = columnX(crane);
                joystick = 1;
                if (crane < 6)
                {
                    held = held < 0 ? supply[crane] : -1;
                    if (held > 0)
                    {
                        dispenser = crane;
                        refillStart = now;
                    }
                    pickupTime = now;
                    sound(d, play, "popup");
                }
                else if (held >= 0 && stackHeight(crane) < 7)
                {
                    blocks.push_back({crane, stackHeight(crane), held});
                    dropColumn = crane;
                    dropTime = now;
                    held = -1;
                    sound(d, play, "thump");
                }
                else if (held < 0)
                {
                    for (auto it = blocks.begin(); it != blocks.end(); ++it)
                        if (it->column == crane && it->row + 1 == stackHeight(crane))
                        {
                            held = it->shape;
                            blocks.erase(it);
                            dropColumn = -1;
                            pickupTime = now;
                            sound(d, play, "popup");
                            break;
                        }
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
                firing = launching = true;
                launchTime = now;
                px = 464;
                py = 425;
                vx = 0;
                vy = 0;
                last = now;
                sound(d, play, "loader");
            }
            else if (!firing)
            {
                if (object >= 0)
                {
                    auto &b = bumpers[object];
                    auto &f = d.image("bumpr" + b.id + ".mbm").frames.front();
                    b.x = std::clamp(x - f.w / 2, 0, 640 - f.w);
                    b.y = std::clamp(y - f.h / 2, 0, 418 - f.h);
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
            else if (now - flipTime >= 250)
            {
                flipTime = now;
                sound(d, play, "flipper");
            }
        }
        return 0;
    }
    void tick(Disc &d, const Play &play, int now)
    {
        if (joystick != 1 && now - craneMotion > 100)
        {
            craneX = columnX(crane);
            joystick = 1;
        }
        if (replay >= 0)
        {
            auto &notes = bookPlayback ? song : recordingData;
            while (nextNote < notes.size() && notes[nextNote].start <= now - replay)
            {
                auto n = notes[nextNote++];
                keyDown(d, play, n.tone, n.voice, replay + n.start);
            }
            if (nextNote == notes.size())
                replay = -1;
        }
        if (slideshow >= 0 && (now - slideshow) >= int(slides.size()) * slideDuration())
            slideshow = -1;
        while (firing && last + 5 <= now)
        {
            last += 5;
            if (launching)
            {
                // The loader pauses at the bottom, then accelerates the ball
                // into the top deflector. Keep this separate from gravity.
                int elapsed = std::max(0, last - launchTime - 420);
                py = 425 - .00087 * elapsed * elapsed;
                if (py > 106)
                    continue;
                launching = false;
                py = 106;
                vx = -525;
                vy = 0;
                score += 10;
                sound(d, play, "bumpjet");
            }
            vy += 1.55;
            px += vx * .005;
            py += vy * .005;
            // Resolve the closest point on a rail, including rounded endpoints.
            auto rail = [&](double x, double y, double x2, double y2, double radius = 12., double bounce = .91) {
                double u = x2 - x, v = y2 - y;
                double t = std::clamp(((px - x) * u + (py - y) * v) / (u * u + v * v), 0., 1.);
                double dx = px - x - t * u, dy = py - y - t * v;
                double length = std::hypot(dx, dy);
                if (length < .001 || length >= radius)
                    return false;
                dx /= length;
                dy /= length;
                px += (radius - length) * dx;
                py += (radius - length) * dy;
                double normal = dx * vx + dy * vy;
                if (normal >= 0)
                    return false;
                vx -= (1 + bounce) * normal * dx;
                vy -= (1 + bounce) * normal * dy;
                return true;
            };
            if (rail(159, 112, 259, 12, 12, 1.) || rail(382, 12, 481, 111, 12, 1.))
            {
                vx *= .82;
                vy *= .62;
                score += 10;
                sound(d, play, "bmpslide");
            }
            if (rail(159, 353, 304, 432) && last - railScoreTime >= 250)
            {
                railScoreTime = last;
                score += 20;
                sound(d, play, "bmpslide");
            }
            rail(440, 325, 406, 361);
            rail(346, 432, 441, 432);
            if (rail(440, 180, 481, 141, 12, 1.))
            {
                vx *= .71;
                vy *= .76;
                score += 5;
            }
            int phase = last - flipTime;
            bool rising = phase >= 0 && phase < 150;
            if (rail(418, 375, 355, rising ? 352 : 425, 18) && rising)
            {
                vx = -110;
                vy = -360;
                score += 5;
            }
            if (px < 171)
            {
                px = 171;
                if (vx < 0)
                    score += 5;
                vx = std::abs(vx) * .6;
                vy *= .65;
            }
            double right = py >= 180 ? 429 : 469;
            if (px > right && vx > 0)
            {
                px = right;
                vx = -vx;
                score += 5;
            }
            if (py < 24)
            {
                py = 24;
                vy = std::abs(vy);
                score += 5;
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
                if (b.id.starts_with("4"))
                {
                    bool vertical = b.id == "4b" || b.id == "4c";
                    int cx = b.x + f.w / 2, cy = b.y + f.h / 2;
                    int ax = vertical ? (b.id == "4c" ? 18 : -18) : 0;
                    int ay = vertical ? 0 : (b.id == "4a" ? -18 : 18);
                    int dx = vertical ? 0 : 44, dy = vertical ? 44 : 0;
                    if (rail(cx + ax, cy + ay, cx - ax + dx, cy - ay + dy, 20, .59) ||
                        rail(cx + ax, cy + ay, cx - ax - dx, cy - ay - dy, 20, .59) ||
                        rail(cx - ax + dx, cy - ay + dy, cx - ax - dx, cy - ay - dy))
                    {
                        score += 200;
                        b.flash = last + 120;
                        sound(d, play, "bmpnojet");
                    }
                    continue;
                }
                if (b.id == "2d")
                {
                    if (rail(b.x + 17, b.y + 17, b.x + 17, b.y + 85, 29))
                    {
                        score += 200;
                        b.flash = last + 120;
                        sound(d, play, "bmpslide");
                    }
                    continue;
                }
                double dx = px - b.x - f.w * .5, dy = py - b.y - f.h * .5, len = std::hypot(dx, dy);
                if (len < 1 || len > 12 + std::min(f.w, f.h) * .5)
                    continue;
                double dot = (vx * dx + vy * dy) / len;
                if (dot >= 0)
                    continue;
                double impulse = std::max(125., -dot) - dot;
                vx += impulse * dx / len;
                vy += impulse * dy / len;
                if (b.flash > last)
                    continue;
                score += b.id.starts_with("1") ? 1000 : 200;
                b.flash = last + 120;
                sound(d, play, "bmpnojet");
            }
        }
    }
    void draw(Disc &d, std::vector<uint32_t> &rgb, int now, const Palette &palette);
};
} // namespace jeep
