#pragma once
#include "activity.hpp"
namespace jeep
{
inline void Activity::draw(Disc &d, std::vector<uint32_t> &rgb, int now, const Palette &palette, int mouseX, int mouseY)
{
    auto remap = [&](const Image &img) {
        Palette colors = img.pal;
        for (int i = 0; i < 16; ++i)
            colors[i] = palette[nearestInk(palette, colors[i])];
        return colors;
    };
    auto dot = [&](int x, int y, uint32_t color) {
        if (x >= 0 && x < 640 && y >= 0 && y < 480)
            rgb[y * 640 + x] = color;
    };
    auto sprite = [&](std::string id, int x, int y, int frame = 0, int width = 0, int height = 0) {
        auto &img = d.image(id + ".mbm");
        auto colors = remap(img);
        auto &f = img.frames.at(frame % img.frames.size());
        if (!width)
            width = f.w;
        if (!height)
            height = f.h;
        for (int j = 0; j < height; j++)
            for (int i = 0; i < width; i++)
            {
                auto c = f.pixels[(j * f.h / height) * f.w + i * f.w / width];
                if (c != f.mask)
                    dot(x + i, y + j, colors[c]);
            }
    };
    auto box = [&](int x, int y, int w, int h) {
        for (int i = 0; i < w; ++i)
        {
            dot(x + i, y, 0xffffff);
            dot(x + i, y + h - 1, 0xffffff);
        }
        for (int j = 0; j < h; ++j)
        {
            dot(x, y + j, 0xffffff);
            dot(x + w - 1, y + j, 0xffffff);
        }
    };
    auto digits = [&](int x, int y, int value, int n) {
        for (int i = n - 1; i >= 0; --i)
        {
            sprite("bumpr6", x + i * 14, y, value % 10);
            value /= 10;
        }
    };
    if (name != "pinball")
    {
        bool high = name == "music";
        bool wide = name == "crane" || name == "puzzle";
        bool inset = name == "scaler" || name == "turvy";
        sprite("music1d", high ? 0 : wide ? 12 : inset ? 8 : 10, high ? 40 : 400);
        sprite("music1f", high ? 575 : wide ? 574 : 570, high ? 36 : 400);
    }
    if (name == "puzzle")
    {
        auto &img = d.image("puzzle" + std::to_string(choice + 6) + ".mbm");
        auto colors = remap(img);
        int k = solved < 0 ? 0 : ((now - solved) / 125) % img.frames.size();
        auto &f = img.frames.at(k);
        int size = 300 / grid;
        bool playing = grid > 1 && solved < 0 && hint <= now;
        for (int j = 0; j < 300; ++j)
            for (int i = 0; i < (playing ? 300 : 304); ++i)
            {
                int u = i, v = j;
                if (playing)
                {
                    int t = tiles[j / size * grid + i / size];
                    u = (t % grid) * size + i % size;
                    v = (t / grid) * size + j % size;
                    if (!i || !j || i % size == 0 || j % size == 0 || (i + 1) % size == 0 || (j + 1) % size == 0)
                    {
                        dot(170 + i, 7 + j, 0);
                        continue;
                    }
                }
                dot(170 + i, 7 + j, colors[f.pixels.at(v * f.w + u)]);
            }
        if (playing && selected >= 0)
            box(170 + (selected % grid) * size, 7 + (selected / grid) * size, size, size);
        sprite("puzzle2d", 93, 45);
        sprite("puzzle2b", 93, 135);
        sprite("puzzle2c", 93, 225);
        sprite("puzzle2e", 498, 225, hint > now);
        sprite(std::array<std::string, 3>{"puzzle3c", "puzzle3a", "puzzle3d"}[choice], 498, 45);
    }
    else if (name == "scaler")
    {
        for (int i = 0; i < 4; ++i)
            sprite("scaler2" + std::string(1, char('c' + i)), 160 + i * 80, 416, i == animal);
        bool pressing = now - scalePress < 115;
        sprite("scaler2a", 238, 280, pressing && !side);
        sprite("scaler2b", 340, 283, pressing && side);
        int phase = (now - since) / 125;
        sprite("scaler1b", 236, 209, phase);
        sprite("scaler1b", 368, 201, phase);
        sprite("scaler1c", 239, 229, phase);
        sprite("scaler1c", 353, 229, phase + 1);
        auto figure = [&](char letter, int x, int y, int percent) {
            auto id = "scaler3" + std::string(1, letter);
            auto &f = d.image(id + ".mbm").frames.front();
            int w = f.w * percent / 100, h = f.h * percent / 100;
            int pose = (now - press < 240 ? 1 : 0) + (percent < 65 ? 3 : 0);
            sprite(id, x - w / 2, y - h, pose, w, h);
        };
        figure("bcad"[animal], 110, animal == 3 ? 352 : 405, 110 - level);
        figure('e', 527, 400, 10 + level);
    }
    else if (name == "xxxclock")
    {
        int m = clockMinutes(now);
        // The sun and moon trace the same ellipse, twelve hours apart.
        // Truncate the displacement before applying the bitmap pivot.
        std::string sky = m >= 360 && m < 1080 ? "clock6a" : "clock6b";
        auto &pivot = d.image(sky + ".mbm").frames.front();
        double orbit = ((m + 360) % 720 - 360) * 3.141592653589793 / 720;
        sprite(sky, 319 + int(370 * std::sin(orbit)) - pivot.x, 216 - int(235 * std::cos(orbit)) - pivot.y);
        sprite("clock3a", 51, 94);
        sprite("clock3b", 468, 281);
        sprite("clock4a", 453, 119);
        sprite("clock4b", 90, 296);
        sprite("clock7a", 201, 341);
        sprite("clock7b", 382, 341);
        sprite("clock7c", 285, 430);
        sprite("clock7d", 390, 411);
        sprite("clock7e", 290, 358);
        sprite("clock7f", 339, 45, m >= 720);
        sprite("clock9a", 285, 410, alarm);
        sprite("clock9b", 190, 425, (dial + 3) % 4);
        int hour = m / 60;
        if (hour > 12)
            hour -= 12;
        sprite("bumpr6", 267, 45, hour / 10);
        sprite("bumpr6", 279, 45, hour % 10);
        sprite("bumpr6", 291, 45, 10);
        sprite("bumpr6", 303, 45, m % 60 / 10);
        sprite("bumpr6", 315, 45, m % 10);
        auto fill = rgb[200 * 640 + 235];
        if (dial)
            for (int i = 0; i < 12; ++i)
            {
                // Win16 uses 3.14 for pi and truncates the absolute position.
                double angle = (i + 1) * (3.14 / 6);
                auto id = "clock5" + std::string(1, char('a' + dial - 1));
                auto &pivot = d.image(id + ".mbm").frames.at(i);
                sprite(id, int(320 + 98 * std::sin(angle)) - pivot.x, int(216 - 98 * std::cos(angle)) - pivot.y, i);
            }
        constexpr uint32_t colors[] = {0xef6300, 0x56ff59, 0x3f8cf9, 0xc447ff};
        for (int y = 92; y <= 340; ++y)
            for (int x = 195; x < 444; ++x)
                if (rgb[y * 640 + x] == fill)
                    dot(x, y, colors[face]);
        // The disc stores one quadrant and a pivot in each bitmap header.
        auto hand = [&](const std::string &id, int position) {
            int index = position % 30;
            auto &im = d.image(id + ".mbm");
            auto colors = remap(im);
            auto &f = im.frames.at(index <= 15 ? index : 30 - index);
            for (int j = 0; j < f.h; ++j)
                for (int i = 0; i < f.w; ++i)
                {
                    auto color = f.pixels[j * f.w + i];
                    if (color != f.mask)
                        dot(319 + (position > 30 ? -1 : 1) * (i - f.x),
                            216 + (position > 15 && position <= 45 ? -1 : 1) * (j - f.y), colors[color]);
                }
        };
        auto pose = [&](Hand id, int mark) {
            return grabbed == id && mouseX >= 0 && mouseY >= 0 ? degrees(mouseX, mouseY) / 6 : mark;
        };
        hand("clock8", pose(Hand::Alarm, alarmMinute / 12));
        hand("clock1", pose(Hand::Hour, m / 12 % 60));
        hand("clock2", pose(Hand::Minute, m % 60));
    }
    else if (name == "music")
    {
        int pose = note >= 0 && now - noteTime < 330 ? 1 + (now - noteTime) / 110 : 0;
        sprite("guitar", 60, 16, noteVoice == 0 ? pose : 0);
        sprite("drum", 420, 30, noteVoice == 1 ? pose : 0);
        sprite("trumpet", 280, 50, noteVoice == 2 ? pose : 0);
        sprite("music1a", 21, 181);
        sprite("music1b", 515, 180, recording);
        sprite("music1c", 527, 227, replay >= 0);
        sprite("book2", 207, 113, book >= 0 ? 0 : 5);
        if (book >= 0)
            sprite("book3", 212, 189, book + 1);
        if (note >= 0 && now - noteTime < 200)
        {
            constexpr int offset[] = {0, 21, 44, 65, 88, 132, 153, 176, 197, 220, 241, 264};
            sprite("music6", 24 + 308 * (note / 12) + offset[note % 12], 319);
        }
    }
    else if (name == "slides")
    {
        auto photo = [&](int n, int x, int y, bool full = false) {
            std::string id = std::string("ss") + (n < 9 ? "0" : "") + std::to_string(n + 1) + ".lbm";
            auto &img = d.image(id);
            auto &f = img.frames[0];
            int w = full ? 640 : 80, h = full ? 480 : 60;
            auto colors = full ? img.pal : remap(img);
            for (int j = 0; j < h; ++j)
                for (int i = 0; i < w; ++i)
                    dot(x + i, y + j, colors[f.pixels[j * f.h / h * f.w + i * f.w / w]]);
        };
        if (slideshow >= 0 && !slides.empty())
        {
            photo(slides[((now - slideshow) / slideDuration()) % slides.size()], 0, 0, true);
            sprite("slides1c", 565, 400);
            return;
        }
        for (int i = 0; i < 12; ++i)
            if (std::find(slides.begin(), slides.end(), i) == slides.end())
                photo(i, (i < 6 ? 13 : 62) + (i % 6) * 93, i < 6 ? 28 : 109);
        for (int i = 0; i < int(slides.size()); ++i)
            photo(slides[i], 80 + i * 93, 231);
        sprite("slides1a", 127, 314);
        sprite("slides1b", 468, 359);
        sprite("slides2", 151, 373, slideSpeed);
        sprite("slides3", 201, 331, track);
    }
    else if (name == "crane")
    {
        int x = craneX;
        int lift = 0;
        for (auto &block : blocks)
            lift = std::max(lift, 40 * (block.row + 1) - 160);
        sprite("crane1", x - 17, -3 - lift);
        sprite("crane4b", x - 14, 103 - lift, held < 0 ? 1 : 0);
        if (held > 0)
            sprite("crane2" + std::string(1, char('a' + held)), x,
                   136 - lift + std::max(0, 128 - (now - pickupTime) / 3), 1);
        for (int i = 0; i < 6; ++i)
        {
            int frame = dispenser == i ? std::min(8, (now - refillStart) / 85) : 8;
            sprite("crane12" + std::string(1, "feabcd"[i]), 20 + 40 * i, 264, frame);
        }
        for (auto &block : blocks)
        {
            int y = 304 - 40 * block.row;
            if (dropColumn == block.column && &block == &blocks.back())
            {
                int elapsed = std::clamp(now - dropTime, 0, 600);
                y = std::min(y, 136 - lift + elapsed * elapsed / 1000);
            }
            sprite("crane2" + std::string(1, char('a' + block.shape)), columnX(block.column), y, 1);
        }
        if (now >= explosion && now - explosion < 600)
            sprite("crane8", 310, 175, (now - explosion) / 100);
        sprite("crane5a", 120, 365, joystick);
        sprite("crane3c", 155, 420, held < 0);
        sprite("crane9", 572, 347, now - explosion < 180);
        sprite("crane13", 372, 359, blueprint);
    }
    else if (name == "turvy")
    {
        sprite("turvy1", 271, 175);
        sprite("turvy2a", 223, 257);
        sprite("turvy2b", 359, 252);
        sprite("turvy5a", 306, 183, dir == 0);
        sprite("turvy5b", 335, 209, dir == 1);
        sprite("turvy5c", 280, 210, dir == 3);
        sprite("turvy5d", 306, 240, dir == 2);
        const char *paths[2][4] = {{"bkbg", "fclc", "aeai", "jdhd"}, {"blbg", "fdid", "aeaj", "kchc"}};
        int from = turn >= 0 ? previousDir : dir;
        std::string id = animal ? "turvy4" : "turvy3";
        // All 12 directed transitions start at a wall. Recover each wall's
        // anchor from the end of the fall from the ceiling to that wall.
        int x = animal ? 58 : 64, y = animal ? 29 : 28;
        if (from == 2)
        {
            // The floor-to-ceiling sequence starts two pixels higher than
            // the orange character's final bounce in the opposite direction.
            auto &landing = d.image(id + "a.mbm").steps.back();
            x += landing.x;
            y += landing.y;
        }
        else if (from != 0)
        {
            auto &landing = d.image(id + paths[animal][0][from] + ".mbm").steps.back();
            x -= landing.x;
            y -= landing.y;
        }
        id += paths[animal][from][dir];
        auto &image = d.image(id + ".mbm");
        // The last steps repeat poses with different offsets as the character settles.
        int tick = dir == from ? 0 : std::min(int(image.steps.size()) - 1, (now - turn) / 110);
        auto &step = image.steps[tick];
        sprite(id, x - step.x, y - step.y, step.id);
    }
    else if (name == "pinball")
    {
        sprite("bumpr8c", 8, 11);
        sprite("bumpr8b", 568, 11);
        sprite("bumpr8a", 488, 420, now - launchTime < 150);
        for (int i = 0; i < int(bumpers.size()); ++i)
        {
            auto &b = bumpers[i];
            if (object == i && mouseX >= 0 && mouseY >= 0)
                sprite("bumpr" + b.id, mouseX - grabX, mouseY - grabY, 1);
            else
                sprite("bumpr" + b.id, b.x, b.y, object == i || b.flash > now);
        }
        sprite("bumpr3a", 338, 345, std::min(4, (now - flipTime) / 50));
        sprite("bumpr3b", 430, 127, launching ? 2 : 0);
        int drained = 5 - shots - int(firing);
        int ticks = (now - drainTime) / 55;
        sprite("bumpr3c", 307, 436, firing ? 0 : std::clamp(4 - ticks, 0, 4));
        int loaderY = launching ? int(py) + 12 : 467;
        if (firing && !launching)
            loaderY = std::min(467, 152 + 10 * ((now - launchTime - loaderDelay) / 55 - 14));
        sprite("bumpr2e", 450, loaderY, launching);
        int shift = drained * 24 - (!firing && ticks < 3 ? 24 : 0);
        for (int i = 0; i < shots; ++i)
            sprite("bumpr2f", 356 + i * 24 + shift, 443);
        for (int i = 1; i <= drained; ++i)
        {
            int x = 150 + 24 * i;
            if (i == drained)
                x = std::max(x, int(drainX + drainVelocity * (ticks + 1)));
            sprite("bumpr2f", x - 12, 443);
        }
        if (firing)
            sprite("bumpr2f", int(px) - 12, int(py) - 12);
        if (score)
            digits(24, 444, score, 9);
    }
}
} // namespace jeep
