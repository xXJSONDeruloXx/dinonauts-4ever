#pragma once
#include "activity_draw.hpp"
#include "media.hpp"
#include <charconv>
#include <functional>
#include <set>
#include <sstream>
namespace jeep
{
using Words = std::vector<std::string>;
// Legacy JEEP seconds use 30 script ticks. Measured against a silent
// Windows 3.1 guest, each tick took roughly 55 ms.
inline int scriptDelay(int count, bool seconds)
{
    return std::clamp(count, 0, 100000) * 55 * (seconds ? 30 : 1);
}
inline int number(std::string_view s, int fallback = 0)
{
    int i = 0;
    if (s.empty() || std::from_chars(s.data(), s.data() + s.size(), i).ec != std::errc{} || i > 100000 || i < -100000)
        return fallback;
    return i;
}
inline std::string word(const Words &w, int i)
{
    return size_t(i) < w.size() ? w[i] : "";
}
inline std::vector<Words> lines(Bytes b)
{
    std::istringstream input(str(b));
    std::string line;
    std::vector<Words> result;
    while (std::getline(input, line))
    {
        line = line.substr(0, line.find("/*"));
        std::istringstream s(key(line));
        Words w;
        for (std::string t; s >> t;)
            w.push_back(t);
        if (!w.empty() && w[0] == "bgtext" && w.size() >= 3)
        {
            if (w.size() == 3 && line.find('"') == line.npos)
            {
                auto pos = input.tellg();
                std::string extra;
                if (std::getline(input, extra) && extra.find('"') != extra.npos)
                    line += extra;
                else if (pos >= 0)
                    input.seekg(pos);
            }
            auto a = line.find('"'), z = line.rfind('"');
            if (a < z)
            {
                w.resize(4);
                w[3] = line.substr(a + 1, z - a - 1);
            }
        }
        if (!w.empty() && w[0][0] != '*' && w[0][0] != 26)
            result.push_back(std::move(w));
    }
    return result;
}
struct Rect
{
    int x = 0, y = 0, w = 0, h = 0;
    bool contains(int a, int b) const
    {
        return a >= x && b >= y && a < x + w && b < y + h;
    }
};
struct Action
{
    std::string op, arg, pic, snd, fileRange;
    bool variable = false;
    int setSpeed = 0;
    int pauseMs = 0;
    int x = 0, y = 0, z = 0, lo = 0, hi = 99999, delay = 0, speed = 1;
    bool chain = false, repeat = false, hold = false, visible = false, flipX = false, flipY = false;
    Words change;
    int dx = 0, dy = 0, passes = 0, stride = 1;
};
struct Group
{
    Rect rect;
    bool automatic = false, enabled = false;
    Words condition;
    std::vector<Action> actions;
    std::vector<int> weights;
    int sequence = -1;
};
struct Sprite
{
    const Image *img;
    int group, x, y, z, first, last, step, start;
    bool loop, hold, backwards, flipX, flipY;
    int dx = 0, dy = 0, travel = 0;
    int variableAction = -1;
    int stride = 1, motionTicks = 0;
    int displacement(int distance, int elapsed) const
    {
        if (!travel)
            return 0;
        elapsed = std::clamp(elapsed, 0, travel);
        if (!motionTicks)
            return int(int64_t(distance) * elapsed / travel);
        // Motion integrates 12-bit fixed-point velocities. Repeated poses
        // consume time but only distinct bitmap records divide the distance.
        int64_t velocity = int64_t(distance) * 4096 / motionTicks;
        return int((velocity * stride * (elapsed / 55 / stride)) >> 12);
    }
};
struct Event
{
    int when, group, index;
};
struct Engine
{
    Disc *disc;
    Words pages;
    std::map<std::string, int> labels;
    std::map<std::string, int> targets;
    std::mt19937 random{1995};
    std::map<std::string, Words> aliases;
    std::set<std::string> local, global;
    std::map<int, std::set<std::string>> pageFlags;
    std::vector<Group> groups;
    std::vector<Sprite> sprites;
    std::vector<Event> events;
    struct Cycle
    {
        int period;
        Words condition;
        std::vector<uint8_t> slots;
        int previous = 0;
        size_t phase = 0;
    };
    std::vector<Cycle> cycles;
    std::array<uint8_t, 256> inkOrder{};
    int paletteTick = 0;
    void advancePalette(int target)
    {
        if (cycles.empty())
            return;
        // Sample the original integer clock on the guest's 55 ms ticks.
        // Cycles share slots. Overlapping rotations run in script order.
        while (paletteTick + 55 <= target - entered)
        {
            paletteTick += 55;
            int units = int(int64_t(paletteTick) * 10 / 167);
            for (auto &cycle : cycles)
            {
                bool enabled = active(cycle.condition);
                if (enabled && units - cycle.previous < cycle.period)
                    continue;
                if (!enabled && !cycle.phase)
                    continue;
                cycle.previous = units;
                auto &slots = cycle.slots;
                do
                {
                    auto first = inkOrder[slots.front()];
                    for (size_t i = 1; i < slots.size(); ++i)
                        inkOrder[slots[i - 1]] = inkOrder[slots[i]];
                    inkOrder[slots.back()] = first;
                    cycle.phase = (cycle.phase + 1) % slots.size();
                } while (!enabled && cycle.phase);
            }
        }
    }
    struct Mouse
    {
        Words condition;
        std::string bitmap;
        Rect area;
        int hotX, hotY;
    };
    std::vector<Mouse> pointers;
    const Mouse *pointerAt(int x, int y) const
    {
        for (auto it = pointers.rbegin(); it != pointers.rend(); ++it)
            if (it->area.contains(x, y) && active(it->condition))
                return &*it;
        return nullptr;
    }
    Words ambient;
    int ambientDelay = 10000, nextAmbient = 0;
    std::mt19937 ambientRng{1995};
    struct Text
    {
        int x, y;
        std::string value;
        std::array<int, 4> ink;
    };
    std::vector<Text> captions;
    std::vector<uint8_t> canvas = std::vector<uint8_t>(640 * 480);
    std::vector<uint32_t> rgb = std::vector<uint32_t>(640 * 480);
    Image *bg = nullptr;
    Palette palette{};
    int page = -1, now = 0, entered = 0, frameTime = 55;
    int playbackSpeed = 1;
    int localMinute = 0;
    std::function<void(const Sample &)> play;
    std::function<void()> silence;
    std::function<void(int)> onEnter;
    std::string music;
    std::set<std::string> missing;
    Activity activity;
    explicit Engine(Disc &d) : disc(&d)
    {
        auto t = std::time(nullptr);
        if (auto tm = std::localtime(&t))
            localMinute = tm->tm_hour * 60 + tm->tm_min;
        for (auto &w : lines(d.files.at("master.sct")))
        {
            auto p = w[0];
            if (!p.ends_with(".sct") && !p.ends_with(".app"))
                continue;
            auto c = p.find(':');
            if (c != p.npos)
            {
                labels[p.substr(0, c)] = int(pages.size());
                p.erase(0, c + 1);
            }
            labels.try_emplace(p, int(pages.size()));
            labels.try_emplace(p.substr(p.find_last_of('/') + 1), int(pages.size()));
            pages.push_back(p);
        }
    }
    void changes(const Words &w)
    {
        std::set<std::string> setLocal, setGlobal;
        bool on = false, g = false;
        for (auto &t : w)
        {
            if (t == "lon" || t == "loff" || t == "gon" || t == "goff")
            {
                on = t.ends_with("on");
                g = t[0] == 'g';
                continue;
            }
            auto &set = g ? global : local;
            auto apply = [&](const std::string &v) {
                if (on)
                    (g ? setGlobal : setLocal).insert(v);
                else
                    set.erase(v);
            };
            if (aliases.contains(t))
                for (auto &v : aliases[t])
                    apply(v);
            else
                apply(t);
        }
        local.insert(setLocal.begin(), setLocal.end());
        global.insert(setGlobal.begin(), setGlobal.end());
    }
    bool active(const Words &w) const
    {
        if (w.empty())
            return true;
        if (word(w, 1) == "numlocals")
        {
            int n = int(local.size());
            return n >= number(word(w, 2)) && n <= number(word(w, 3));
        }
        bool globalScope = word(w, 1) == "global";
        bool yes = true, positive = w[0] == "ifstate";
        for (size_t i = 2; i < w.size(); i++)
        {
            if (w[i] == "global" || w[i] == "local")
            {
                globalScope = w[i] == "global";
                continue;
            }
            const auto &flags = globalScope ? global : local;
            if (aliases.contains(w[i]))
            {
                for (auto &v : aliases.at(w[i]))
                    yes &= (flags.contains(v) == positive);
            }
            else
                yes &= (flags.contains(w[i]) == positive);
        }
        return yes;
    }
    void refresh()
    {
        for (int i = 0; i < int(groups.size()); i++)
        {
            auto &g = groups[i];
            bool enabled = active(g.condition);
            if (enabled == g.enabled)
                continue;
            g.enabled = enabled;
            if (!enabled)
            {
                std::erase_if(sprites, [&](auto &s) { return s.group == i; });
                std::erase_if(events, [&](auto &e) { return e.group == i; });
            }
            else if (g.automatic)
                events.push_back({now, i, 0});
            else if (g.actions.front().visible)
            {
                auto &a = g.actions.front();
                if (disc->files.contains(a.pic))
                {
                    auto &im = disc->animation(a.pic, a.fileRange);
                    int k = std::clamp(a.lo, 0, int(im.steps.size()) - 1);
                    sprites.push_back({&im, i, a.x, a.y, a.z, k, k, 1, now, false, true, false, a.flipX, a.flipY});
                }
            }
        }
    }
    void load(int id)
    {
        if (id < 0 || size_t(id) >= pages.size())
            return;
        if (silence)
            silence();
        if (page >= 0)
            pageFlags[page] = local;
        page = id;
        if (onEnter)
            onEnter(page);
        entered = now;
        frameTime = 55;
        playbackSpeed = 1;
        bg = nullptr;
        music.clear();
        local = pageFlags[id];
        aliases.clear();
        events.clear();
        sprites.clear();
        cycles.clear();
        paletteTick = 0;
        std::iota(inkOrder.begin(), inkOrder.end(), 0);
        pointers.clear();
        groups.clear();
        palette = {};
        captions.clear();
        targets.clear();
        ambient.clear();
        ambientDelay = 10000;
        activity = Activity{};
        if (pages[id].ends_with(".app"))
        {
            bg = &disc->image(activity.enter(pages[id], now, localMinute));
            palette = bg->pal;
            return;
        }
        if (!disc->files.contains(pages[id]))
        {
            missing.insert(pages[id]);
            return;
        }
        std::array<int, 4> ink{-1, 0, 15, -1};
        Words cond;
        Rect hot;
        bool automatic = false, chain = false, explicitHot = false;
        int dx = 0, dy = 0, passes = 0, stride = 1;
        int alternatives = 0, ambientCount = 0;
        std::vector<int> weights;
        bool sequence = false, inQuote = false;
        std::string label;
        for (auto &w : lines(disc->files.at(pages[id])))
        {
            if (inQuote || w.front().starts_with('"'))
            {
                for (auto &token : w)
                    if (std::count(token.begin(), token.end(), '"') % 2)
                        inQuote = !inQuote;
                continue;
            }
            if (w.front() == "q")
                continue;
            auto t = w[0];
            auto get = [&](int i) { return word(w, i); };
            auto num = [&](int i) { return number(get(i)); };
            auto rect = [&](int i) { return Rect{num(i), num(i + 1), num(i + 2), num(i + 3)}; };
            if (t == "ambient_sounds")
            {
                ambientCount = num(1);
                if (get(2) == "pause")
                    ambientDelay =
                        get(3) == "secs" ? std::clamp(num(4), 1, 60) * 1000 : std::clamp(num(3), 1, 1000) * 55;
                nextAmbient = now + ambientDelay;
                continue;
            }
            if (ambientCount > 0 && t.ends_with(".voc"))
            {
                if (disc->files.contains(t))
                    ambient.push_back(t);
                else
                    missing.insert(t);
                --ambientCount;
                continue;
            }
            if (t.ends_with(':'))
            {
                label = t.substr(0, t.size() - 1);
                continue;
            }
            if (t == "music")
            {
                music = get(1) + "gm.mid";
                continue;
            }
            if (t == "moveto")
            {
                dx = num(1);
                dy = num(2);
                passes = stride = 1;
                for (int i = 3; i + 1 < int(w.size()); ++i)
                {
                    if (get(i) == "time")
                        passes = std::clamp(num(i + 1), 1, 300);
                    if (get(i) == "stepsize")
                        stride = std::clamp(num(i + 1), 1, 300);
                }
                continue;
            }
            if (t == "mouse")
            {
                if (disc->files.contains(get(1)))
                    pointers.push_back({cond, get(1), w.size() >= 6 ? rect(2) : Rect{0, 0, 640, 480}, num(6), num(7)});
                else
                    missing.insert(get(1));
                continue;
            }
            if (t == "speed" && w.size() >= 2 && !groups.empty())
            {
                groups.back().actions.back().setSpeed = std::clamp(num(1), -100, 100);
                auto &c = groups.back().actions.back().change;
                c.insert(c.end(), w.begin() + 2, w.end());
                continue;
            }
            if (t == "textcolor")
                for (int k = 0; k < 4; ++k)
                    ink[k] = num(k + 1);
            if (t == "bgtext")
                captions.push_back({num(1), num(2), get(3), ink});
            if (t == "background")
            {
                if (!disc->files.contains(get(1)))
                {
                    missing.insert(get(1));
                    continue;
                }
                bg = &disc->image(get(1));
                palette = bg->pal;
                continue;
            }
            if (t == "framerate" && num(1) > 0)
                frameTime = std::max(1, 1000 / num(1));
            if (t == "xtra_color" && num(1) >= 0 && num(1) < 256)
            {
                auto channel = [&](int i) { return std::clamp(num(i), 0, 63) * 255 / 64; };
                palette[num(1)] = (channel(2) << 16) | (channel(3) << 8) | channel(4);
            }
            if (t == "color_cycle" && w.size() > 3)
            {
                Cycle cycle{std::max(1, num(1)), cond, {}};
                for (size_t i = 2; i < w.size(); ++i)
                    cycle.slots.push_back(uint8_t(number(w[i])));
                cycles.push_back(std::move(cycle));
            }
            if (t == "switch" && w.size() > 2 && number(w[2], -1) < 0)
                aliases[w[1]] = Words(w.begin() + 2, w.end());
            if (t == "ifstate" || t == "ifnotstate" || t == "endif")
            {
                cond = t == "endif" ? Words{} : w;
                automatic = chain = explicitHot = false;
                alternatives = 0;
                weights.clear();
                label.clear();
                continue;
            }
            if (t == "autoclick")
            {
                automatic = true;
                chain = explicitHot = false;
                continue;
            }
            if (t == "hotspot" || t == "sequence" || t == "weighted")
            {
                hot = rect(1);
                explicitHot = true;
                chain = false;
                weights.clear();
                sequence = t == "sequence";
                if (t == "weighted")
                    for (int j = 5; j < int(w.size()); ++j)
                        weights.push_back(std::max(0, num(j)));
                alternatives = sequence ? num(5) : int(weights.size());
                continue;
            }
            if (t == "lon" || t == "loff" || t == "gon" || t == "goff")
            {
                if (!groups.empty())
                {
                    auto &c = groups.back().actions.back().change;
                    c.insert(c.end(), w.begin(), w.end());
                }
                continue;
            }
            if (!groups.empty() && number(t, -1) >= 0 && std::find(w.begin(), w.end(), "clicknext") != w.end())
            {
                groups.back().actions.back().chain = chain = true;
                continue;
            }
            Action a;
            Rect r;
            if (t == "operation" || t == "qoperation" || t == "timer")
            {
                int j = 5;
                if (t == "timer")
                {
                    bool seconds = get(1) == "secs";
                    j = seconds ? 3 : 2;
                    a.delay = scriptDelay(num(j - 1), seconds);
                    while (j < int(w.size()) && get(j) == "0")
                        ++j;
                    if (!a.delay)
                        continue;
                }
                else
                    r = rect(1);
                a.op = get(j);
                a.arg = get(j + 1);
                if (a.op == "sound")
                {
                    a.snd = a.arg;
                    // In the Win3.1 reference, pause 40 adds about 2.2 s
                    // and pause secs 3 adds about 5 s after the same voice.
                    if (get(j + 2) == "pause")
                    {
                        bool seconds = get(j + 3) == "secs";
                        a.pauseMs = scriptDelay(num(j + (seconds ? 4 : 3)), seconds);
                    }
                }
                a.chain = std::find(w.begin(), w.end(), "clicknext") != w.end();
            }
            else if (t.starts_with("anim"))
            {
                a.snd = get(1);
                int j = get(2) == "loop" ? 3 : 2;
                a.pic = get(j++);
                auto colon = a.pic.find(':');
                if (colon != std::string::npos)
                {
                    if (colon == 3 && a.pic[1] == '-' && a.pic[0] < a.pic[2] && a.pic.find('*', 4) != std::string::npos)
                        a.fileRange = a.pic;
                    auto c = a.pic.substr(0, 1);
                    a.pic.erase(0, colon + 1);
                    auto star = a.pic.find('*');
                    if (star != std::string::npos)
                        a.pic.replace(star, 1, c);
                }
                if (get(j) == "range")
                {
                    std::string range = get(j + 1);
                    j += 2;
                    a.lo = number(range) - 1;
                    a.hi = number(range.substr(range.find('-') + 1)) - 1;
                }
                while (get(j) == "xflip" || get(j) == "yflip")
                {
                    if (get(j++) == "xflip")
                        a.flipX = true;
                    else
                        a.flipY = true;
                }
                a.x = num(j++);
                a.y = num(j++);
                if (get(j) == "z")
                {
                    a.z = num(j + 1);
                    j += 2;
                }
                r = {a.x, a.y, num(j), num(j + 1)};
                a.op = get(j + 3);
                a.arg = get(j + 4);
                a.chain = a.op == "clicknext";
                a.dx = dx;
                a.dy = dy;
                a.passes = passes;
                a.stride = stride;
                dx = dy = passes = 0;
                stride = 1;
                a.repeat = get(j + 4) == "repeat";
                a.speed = num(j + 5);
                a.variable = get(j + 5) == "variable";
                if (!a.speed)
                    a.speed = 1;
                a.visible = t == "animate" || t == "anim";
                a.hold = t == "animhs" || t == "animhse" || num(j + 2) > 0;
            }
            else
                continue;
            if (!chain || groups.empty())
            {
                if (explicitHot)
                    r = hot;
                groups.push_back({r, automatic, false, cond, {}});
                if (alternatives > 0)
                {
                    groups.back().weights = weights;
                    groups.back().sequence = sequence ? 0 : -1;
                }
                if (!label.empty())
                {
                    targets[label] = int(groups.size() - 1);
                    label.clear();
                }
            }
            groups.back().actions.push_back(a);
            automatic = explicitHot = false;
            chain = alternatives > 0 ? --alternatives > 0 : a.chain;
        }
        refresh();
    }
    void setPlaybackSpeed(int speed)
    {
        if (speed == playbackSpeed || !speed)
            return;
        playbackSpeed = speed;
        for (auto &s : sprites)
        {
            if (s.variableAction < 0)
                continue;
            int n = s.last - s.first + 1;
            int k = (now - s.start) / s.step;
            if (s.loop)
                k %= n;
            if (k >= n)
                continue;
            // Keep the currently visible frame when switching direction.
            if ((speed < 0) != s.backwards)
                k = n - 1 - k;
            s.backwards = speed < 0;
            s.step = std::abs(speed) * frameTime;
            s.start = now - k * s.step;
            for (auto &event : events)
                if (event.group == s.group && event.index == -s.variableAction - 1)
                    event.when = now + (n - k) * s.step;
        }
    }
    void execute(int group, int index)
    {
        auto &g = groups.at(group);
        if (!g.enabled)
            return;
        if (index < 0)
        {
            auto &a = g.actions.at(-index - 1);
            if (a.setSpeed)
                setPlaybackSpeed(a.setSpeed);
            changes(a.change);
            if (a.op == "newbg" && disc->files.contains(a.arg))
            {
                bg = &disc->image(a.arg);
                palette = bg->pal;
            }
            if (a.op == "forward" || a.op == "forwardmo")
            {
                load(page + 1);
                return;
            }
            if (a.op == "backward" || a.op == "backwardmo")
            {
                load(page - 1);
                return;
            }
            if (a.op == "page" || a.op == "pagemo")
            {
                if (labels.contains(a.arg))
                    load(labels.at(a.arg));
                else if (number(a.arg) > 0 && number(a.arg) <= int(pages.size()))
                    load(number(a.arg) - 1);
                else
                    missing.insert(a.arg);
                return;
            }
            if (a.op == "click" && targets.contains(a.arg))
            {
                int target = targets.at(a.arg);
                if (groups[target].enabled)
                    events.push_back({now + frameTime, target, 0});
            }
            if (!a.change.empty() || a.op == "newstate")
                refresh();
            if (a.chain && size_t(-index) < g.actions.size() && g.enabled)
                events.push_back({now, group, -index});
            return;
        }
        if (index == 0 && g.sequence >= 0)
        {
            index = g.sequence;
            g.sequence = (index + 1) % int(g.actions.size());
        }
        else if (index == 0 && !g.weights.empty())
        {
            int sum = std::accumulate(g.weights.begin(), g.weights.end(), 0);
            if (sum > 0)
            {
                int v = random() % sum;
                while (index + 1 < int(g.actions.size()) && index + 1 < int(g.weights.size()) &&
                       (v -= g.weights[index]) >= 0)
                    ++index;
            }
        }
        auto &a = g.actions.at(index);
        int duration = a.delay;
        if (!a.pic.empty() && a.pic != "0")
        {
            if (!disc->files.contains(a.pic))
                missing.insert(a.pic);
            else
            {
                auto &im = disc->animation(a.pic, a.fileRange);
                int lo = std::clamp(a.lo, 0, int(im.steps.size()) - 1),
                    hi = std::clamp(a.hi, lo, int(im.steps.size()) - 1);
                int speed = a.variable ? playbackSpeed : a.speed;
                int ticks = std::min(100, std::abs(speed));
                int dt = ticks * frameTime;
                duration = (hi - lo + 1) * dt;
                int travel = a.passes * duration;
                if (travel)
                    duration = travel;
                std::erase_if(sprites, [&](auto &s) { return s.group == group; });
                sprites.push_back({&im,
                                   group,
                                   a.x,
                                   a.y,
                                   a.z,
                                   lo,
                                   hi,
                                   dt,
                                   now,
                                   a.repeat,
                                   a.hold || (lo == hi && !travel),
                                   speed < 0,
                                   a.flipX,
                                   a.flipY,
                                   a.dx,
                                   a.dy,
                                   travel,
                                   a.variable ? index : -1,
                                   a.stride,
                                   int(im.frames.size()) * a.passes * ticks});
            }
        }
        if (!a.snd.empty() && a.snd != "0")
        {
            if (disc->files.contains(a.snd) && (a.snd.ends_with(".voc") || a.snd.ends_with(".vocv")))
            {
                auto &sample = disc->sound(a.snd);
                if (play)
                    play(sample);
                duration = std::max(duration, int(sample.pcm.size() * 1000 / sample.rate));
            }
            else
                missing.insert(a.snd);
        }
        if (!a.repeat)
            events.push_back({now + duration + a.pauseMs, group, -index - 1});
    }
    void slideMusic()
    {
        if (activity.name != "slides")
            return;
        // ss_songs order from the Windows installation profile.
        static constexpr const char *tracks[] = {"sarh", "cubh", "such", "croh", "mush", "thmh"};
        music = activity.slideshow < 0 ? "" : std::string("activity/") + tracks[activity.track] + "gm.mid";
    }
    void tick(int target)
    {
        for (int count = 0; count < 10000; ++count)
        {
            auto it = std::min_element(events.begin(), events.end(), [](auto a, auto b) { return a.when < b.when; });
            if (!ambient.empty() && nextAmbient <= target && (it == events.end() || nextAmbient < it->when))
            {
                auto &clip = disc->sound(ambient[ambientRng() % ambient.size()]);
                if (play)
                    play(clip);
                nextAmbient += ambientDelay + int(clip.pcm.size() * 1000 / clip.rate);
                continue;
            }
            if (it == events.end() || it->when > target)
            {
                advancePalette(target);
                now = target;
                if (!activity.name.empty())
                {
                    activity.tick(*disc, play, target);
                    slideMusic();
                }
                return;
            }
            Event e = *it;
            events.erase(it);
            advancePalette(e.when);
            now = e.when;
            execute(e.group, e.index);
        }
        throw std::runtime_error("script loop");
    }
    void click(int x, int y)
    {
        if (!activity.name.empty())
        {
            int delta = activity.click(*disc, play, x, y, now);
            slideMusic();
            if (delta)
                load(page + delta);
            return;
        }
        // A hotspot can both update switches and leave the scene. Dispatch
        // state changes before navigation destroys the current event queue.
        std::vector<int> activeHits;
        for (int i = 0; i < int(groups.size()); ++i)
        {
            auto &g = groups[i];
            if (g.enabled && !g.automatic && g.rect.contains(x, y))
                activeHits.push_back(i);
        }
        for (int i : activeHits)
            if (groups[i].actions.front().op == "newstate")
                events.push_back({now, i, 0});
        for (int i : activeHits)
            if (groups[i].actions.front().op != "newstate")
                events.push_back({now, i, 0});
        tick(now);
    }
    void draw(const Frame &f, int x, int y, const Sprite *sprite = nullptr)
    {
        std::array<int, 256> lookup;
        lookup.fill(-1);
        if (sprite && sprite->flipX)
            x -= f.w;
        if (sprite && sprite->flipY)
            y -= f.h;
        for (int j = std::max(0, -y); j < std::min(f.h, 480 - y); ++j)
            for (int i = std::max(0, -x); i < std::min(f.w, 640 - x); ++i)
            {
                int sx = sprite && sprite->flipX ? f.w - i - 1 : i;
                int sy = sprite && sprite->flipY ? f.h - j - 1 : j;
                int c = f.pixels[sy * f.w + sx];
                if (sprite && c == f.mask)
                    continue;
                if (sprite && (c >= 16 || sprite->img->pal[c] != palette[c]))
                {
                    if (lookup[c] < 0)
                        lookup[c] = nearestInk(palette, sprite->img->pal[c]);
                    c = lookup[c];
                }
                canvas[(y + j) * 640 + x + i] = uint8_t(c);
            }
    }
    void render(int mouseX = -1, int mouseY = -1)
    {
        std::fill(canvas.begin(), canvas.end(), 0);
        if (bg)
            draw(bg->frames[0], 0, 0);
        std::stable_sort(sprites.begin(), sprites.end(), [](auto &a, auto &b) { return a.z < b.z; });
        for (auto &s : sprites)
        {
            int n = s.last - s.first + 1, k = (now - s.start) / s.step;
            if (s.travel && now - s.start >= s.travel && !s.hold)
                continue;
            if (s.loop || (s.travel && now - s.start < s.travel))
                k %= n;
            if (k >= n && !s.hold)
            {
                if (!groups[s.group].actions.front().visible)
                    continue;
                k = 0;
            }
            k = std::min(n - 1, k);
            auto step = s.img->steps[s.backwards ? s.last - k : s.first + k];
            draw(s.img->frames[step.id], s.x + s.displacement(s.dx, now - s.start) + (s.flipX ? step.x : -step.x),
                 s.y + s.displacement(s.dy, now - s.start) + (s.flipY ? step.y : -step.y), &s);
        }
        for (auto &line : captions)
        {
            auto font = disc->files.at("fonts/system.fnt");
            int x = line.x;
            for (unsigned char ch : line.value)
            {
                auto off = u16(font, ch * 2);
                if (!off)
                    continue;
                auto h = slice(font, off, 5);
                int base = line.y + int16_t(u16(h, 3));
                auto bits = slice(font, off + 5, h[1] * h[2]);
                for (int y = 0; y < h[1]; y++)
                    for (int i = 0; i < h[0] && i < h[2] * 4; ++i)
                    {
                        int color = line.ink[(bits[y * h[2] + i / 4] >> (6 - 2 * (i % 4))) & 3];
                        if (color >= 0 && x + i >= 0 && x + i < 640 && base + y >= 0 && base + y < 480)
                            canvas[(base + y) * 640 + x + i] = uint8_t(color);
                    }
                x += h[0] + 1;
            }
        }
        if (mouseX >= 0 && mouseY >= 0)
            if (auto pointer = pointerAt(mouseX, mouseY); pointer && pointer->bitmap != "clear.bbm")
            {
                auto &image = disc->image(pointer->bitmap);
                Sprite cursor{};
                cursor.img = &image;
                draw(image.frames.front(), mouseX - pointer->hotX, mouseY - pointer->hotY, &cursor);
            }
        auto pal = palette;
        if (!cycles.empty())
            for (size_t i = 0; i < pal.size(); ++i)
                pal[i] = palette[inkOrder[i]];
        for (size_t i = 0; i < canvas.size(); ++i)
            rgb[i] = pal[canvas[i]];
        if (!activity.name.empty())
            activity.draw(*disc, rgb, now, pal, mouseX, mouseY);
    }
};
} // namespace jeep
