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
    int minutes = 0, clockStart = 0, alarm = 0, alarmMinute = 0, checkedTicks = 0;
    enum class Hand
    {
        None,
        Minute,
        Hour,
        Alarm
    };
    Hand grabbed = Hand::None;
    bool dragging() const
    {
        return object >= 0 || grabbed != Hand::None;
    }
    static int clockDelta(int target, int value, int period)
    {
        int delta = target - value % period;
        if (delta > period / 2)
            delta -= period;
        if (delta < -period / 2)
            delta += period;
        return delta;
    }
    static int degrees(int x, int y)
    {
        double a = std::atan2(double(x - 319), double(216 - y));
        return (int(std::round(a * 180 / 3.141592653589793)) + 360) % 360;
    }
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
    int grabX = 0, grabY = 0;
    int drainTime = -10000, drainX = 0;
    double drainVelocity = 0;
    bool firing = false, launching = false;
    int launchTime = -2000, flipTime = -2000;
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
            bumpers = {{"1a", 246, 323}, {"1b", 493, 142}, {"1c", 496, 222}, {"1g", 497, 303}, {"1d", 549, 103},
                       {"5", 562, 178},  {"1f", 562, 256}, {"1h", 571, 343}, {"4a", 23, 181},  {"4b", 77, 121},
                       {"4c", 160, 117}, {"4d", 22, 98},   {"2d", 384, 194}, {"2d", 82, 264}};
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
        if (grabbed != Hand::None)
        {
            int angle = degrees(x, y);
            if (grabbed == Hand::Alarm)
                alarmMinute = angle * 2;
            else
            {
                int value = clockMinutes(now);
                int delta =
                    grabbed == Hand::Minute ? clockDelta(angle / 6, value, 60) : clockDelta(angle * 2, value, 720);
                minutes = (value + delta + 1440) % 1440;
                clockStart = now;
                checkedTicks = 0;
            }
            grabbed = Hand::None;
            return 0;
        }
        if (name == "pinball" && object >= 0)
        {
            auto &b = bumpers[object];
            auto &f = d.image("bumpr" + b.id + ".mbm").frames.front();
            b.x = std::clamp(x - grabX, 0, 640 - f.w);
            b.y = std::clamp(y - grabY, 0, 480 - f.h);
            object = -1;
            return 0;
        }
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
            auto reset = [&] {
                checkedTicks = 0;
                minutes = value;
                clockStart = now;
            };
            if (in(201, 341, 58, 68) || in(382, 341, 58, 68))
            {
                reset();
                clockDirection = x < 300 ? -1 : 1;
                clockStopped = false;
                sound(d, play, "ratchet");
            }
            else if (in(280, 350, 80, 56))
            {
                reset();
                clockDirection = 0;
                clockStopped = true;
            }
            else if (in(190, 425, 81, 30))
            {
                dial = 1 + (x - 190) / 27;
                sound(d, play, "numchng");
            }
            else if (in(390, 410, 75, 58))
            {
                face = (face + 1) % 4;
                sound(d, play, "colorchg");
            }
            else if (in(285, 410, 81, 20))
                alarm = (x - 285) / 27;
            else if (in(285, 430, 81, 40))
                alarm = 3;
            else if (std::hypot(x - 319, y - 216) <= 120)
            {
                int mark = degrees(x, y) / 6;
                int minute = std::abs(clockDelta(mark, value, 60));
                int hour = std::abs(clockDelta(mark, value / 12, 60));
                int bell = std::abs(clockDelta(mark, alarmMinute / 12, 60));
                grabbed = bell < std::min(hour, minute) ? Hand::Alarm : minute <= hour ? Hand::Minute : Hand::Hour;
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
            if (in(485, 415, 155, 60) && !firing && now - drainTime >= 165)
            {
                if (shots == 0)
                {
                    score = 0;
                    shots = 5;
                    drainTime = -10000;
                }
                shots--;
                firing = launching = true;
                skipContacts = false;
                gateOpen = true;
                previousHit = -1;
                launchTime = now;
                px = 464;
                py = 455;
                vx = 0;
                vy = 0;
                last = now + loaderDelay;
                sound(d, play, "loader");
            }
            else
            {
                for (int i = 0; i < int(bumpers.size()); i++)
                {
                    auto &b = bumpers[i];
                    auto &f = d.image("bumpr" + b.id + ".mbm").frames.front();
                    if (in(b.x, b.y, f.w, f.h) && f.pixels[(y - b.y) * f.w + x - b.x] != f.mask)
                    {
                        object = i;
                        grabX = x - b.x;
                        grabY = y - b.y;
                        return 0;
                    }
                }
                if (in(338, 345, 106, 90) && now - flipTime >= 250)
                {
                    flipTime = now;
                    sound(d, play, "flipper");
                    if (firing && px >= 338 && px < 444 && py >= 345 && py < 435)
                    {
                        py = 345;
                        vx -= 4;
                        vy = -40;
                    }
                }
            }
        }
        return 0;
    }
    void tick(Disc &d, const Play &play, int now)
    {
        if (name == "xxxclock" && clockDirection && alarm < 3)
        {
            int ticks = (now - clockStart) / 55;
            int first = ((alarmMinute - minutes) * clockDirection % 720 + 720) % 720;
            if (!first)
                first = 720;
            // A headless step can pass the alarm without landing on its minute.
            for (int t = first + (checkedTicks + 720 - first) / 720 * 720; t <= ticks; t += 720)
                sound(d, play, std::array<std::string, 3>{"alarmclk", "alrmmus", "alrmbuzz"}[alarm]);
            checkedTicks = ticks;
        }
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
        while (firing && last + 55 <= now)
        {
            last += 55;
            if (launching)
            {
                int step = (last - launchTime - loaderDelay) / 55;
                py = 455 - 1.5 * step * (step + 1);
                vy = -3 * step;
                if (py >= 181)
                    continue;
                launching = false;
                continue;
            }
            if (object >= 0)
                continue;
            if (!d.pinTable)
                d.pinTable.emplace(d.files.at("winjeep.exe"));
            pinStep(d, play);
        }
    }
    static constexpr int loaderDelay = 245;
    int previousHit = -1;
    bool gateOpen = false;
    bool skipContacts = false;
    uint32_t jetSeed = 1;
    double jitter()
    {
        // The Win16 runtime uses a 32-bit linear congruential generator.
        // Keep jet variation independent of puzzle shuffles and UI events.
        jetSeed = 0x015a4e35u * jetSeed + 1;
        return 2. * ((jetSeed >> 16) & 32767) / 32767. - 1.;
    }
    void pinStep(Disc &d, const Play &play)
    {
        double oldX = px, oldY = py;
        vy += .9;
        for (int depth = 0; depth < 4; ++depth)
        {
            double first = 2;
            int hit = -1, edge = 0;
            double tx = 0, ty = 0;
            for (int i = 0; !skipContacts && i < 24; ++i)
            {
                if (i == previousHit || (i == 22 && gateOpen))
                    continue;
                int x = 0, y = 0;
                if (i < 14)
                {
                    auto &b = bumpers[i];
                    x = b.x;
                    y = b.y;
                    if (i < 8)
                    {
                        auto &f = d.image("bumpr" + b.id + ".mbm").frames.front();
                        x += f.x;
                        y += f.y;
                    }
                }
                auto &h = d.pinTable->shapes[i].hull;
                for (int j = 0; j < int(h.size()); ++j)
                {
                    auto a = h[j], b = h[(j + 1) % h.size()];
                    double dx = b.x - a.x, dy = b.y - a.y;
                    double denom = vx * dy - vy * dx;
                    if (std::abs(denom) < 1.e-8)
                        continue;
                    double ax = x + a.x - px, ay = y + a.y - py;
                    double t = (ax * dy - ay * dx) / denom;
                    if (std::max(int(px), int(px + vx)) < x + std::min(a.x, b.x) ||
                        std::min(int(px), int(px + vx)) > x + std::max(a.x, b.x) ||
                        std::max(int(py), int(py + vy)) < y + std::min(a.y, b.y) ||
                        std::min(int(py), int(py + vy)) > y + std::max(a.y, b.y))
                        continue;
                    if (py > 435 && (i == 16 || i == 17))
                        continue;
                    auto sweepSide = [&](PinTable::Point p) {
                        return double(int(px + vx) - int(px)) * (y + p.y - int(py)) -
                               double(int(py + vy) - int(py)) * (x + p.x - int(px));
                    };
                    auto side = [&](double x0, double y0) {
                        return dx * (int(y0) - y - a.y) - dy * (int(x0) - x - a.x);
                    };
                    // The broad phase uses truncated pixel coordinates. The
                    // intersection itself uses the continuous path, so an
                    // endpoint touching a rail can give a small negative t.
                    if (side(px, py) * side(px + vx, py + vy) <= 0 && std::abs(t) < std::abs(first) &&
                        sweepSide(a) * sweepSide(b) <= 0)
                    {
                        first = t;
                        hit = i;
                        edge = j;
                        tx = dx;
                        ty = dy;
                    }
                }
            }
            if (hit < 0)
            {
                px += vx;
                py += vy;
                previousHit = -1;
                break;
            }
            auto &s = d.pinTable->shapes[hit];
            score += s.points;
            if (hit < 14)
                bumpers[hit].flash = last + 120;
            px = std::round(px + first * vx);
            py = std::round(py + first * vy);
            if (s.jet && (std::abs(vx) >= 2 || std::abs(vy) >= 2))
            {
                double theta = edge * PinTable::angle;
                vx = 20 * std::cos(theta) + jitter();
                vy = 20 * std::sin(theta) + jitter() + .9;
                sound(d, play, "bumpjet");
            }
            else
            {
                double projection = 2 * (tx * vx + ty * vy) / (tx * tx + ty * ty);
                vx = (projection * tx - vx) * s.bounce;
                vy = (projection * ty - vy) * s.bounce;
                sound(d, play, "bmpnojet");
            }
            previousHit = hit;
        }
        // Escape a contact that leaves the ball almost stationary on a rail.
        skipContacts = std::abs(px - oldX) < 2 && std::abs(py - oldY) < 2;
        if (py < 100)
            gateOpen = false;
        if (px <= 168)
        {
            px = 169;
            vx = vy = 1;
        }
        if (px >= 475)
        {
            px = 471;
            vx = -1;
            vy = 1;
        }
        if (py >= 460)
        {
            py = 458;
            vy = -2;
        }
        if (py >= 455)
        {
            py = 455;
            drainTime = last;
            drainX = int(px);
            drainVelocity = std::min(-1., vx);
            firing = false;
        }
    }
    void draw(Disc &d, std::vector<uint32_t> &rgb, int now, const Palette &palette, int mouseX, int mouseY);
};
} // namespace jeep
