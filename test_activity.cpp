#include "session.hpp"
using namespace jeep;

static void check(bool ok, const char *message)
{
    if (!ok)
        throw std::runtime_error(message);
}
int main(int argc, char **argv)
try
{
    if (argc != 2)
        return 2;
    Disc disc(argv[1]);
    {
        // Six 4-pixel rows. One erroneous run is 6 pixels wide.
        Frame damaged{4, 6, 0, 0, 255, std::vector<uint8_t>(24, 1)};
        Frame clean{4, 6, 0, 0, 255, std::vector<uint8_t>(24, 2)};
        std::vector<uint8_t> body{253, 1, 251, 9, 253, 3, 253, 4, 253, 5, 253, 6};
        check(Image::recover(damaged, clean, body) == 1, "row alignment recovery");
        for (int i = 0; i < 24; ++i)
            check(damaged.pixels[i] == 1 + i / 4, "damaged row isolation");
        clean.x = 1;
        check(!Image::recover(damaged, clean, body), "unrelated replacement frame");
        auto &city = disc.image("chronos/cityclk1.mbm");
        check(!city.clipped && (city.recoveredRows == 2 || !city.recoveredRows), "city clock alignment");
    }
    Engine e(disc);
    {
        Engine colors(disc);
        colors.load(colors.labels.at("chronos1.sct"));
        check(colors.palette[16] == 0xfbfbfb && colors.palette[17] == 0xfb00fb, "extra color precision");
        colors.tick(165);
        check(colors.inkOrder[13] == 13, "palette clock rounds down");
        colors.tick(220);
        check(colors.inkOrder[13] == 16 && colors.inkOrder[19] == 13, "first palette rotation");
        colors.tick(440);
        check(colors.inkOrder[13] == 17, "second palette rotation");
        colors.load(colors.labels.at("trvyscrb.sct"));
        colors.tick(660);
        check(colors.inkOrder[14] == 26 && colors.inkOrder[12] == 20 && colors.inkOrder[17] == 12,
              "overlapping cycles share palette entries");
        auto stepped = colors;
        colors.tick(8888);
        for (int t = 661; t <= 8888; ++t)
            stepped.tick(t);
        check(colors.inkOrder == stepped.inkOrder, "palette independent of render rate");
    }
    check(scriptDelay(3, true) == 4950 && scriptDelay(60, false) == 3300, "script timer units");
    {
        Engine dialogue(disc);
        dialogue.load(dialogue.labels.at("jam2.sct"));
        bool found = false;
        for (int i = 0; i < int(dialogue.groups.size()); ++i)
        {
            auto &group = dialogue.groups[i];
            auto &cue = group.actions.front();
            if (cue.snd != "vo/thorny/2036.voc")
                continue;
            found = true;
            check(cue.pauseMs == 1650, "dialogue pause units");
            dialogue.events.clear();
            group.enabled = true;
            dialogue.execute(i, 0);
            auto &clip = disc.sound(cue.snd);
            int end = int(clip.pcm.size() * 1000 / clip.rate);
            check(dialogue.events.size() == 1 && dialogue.events.front().when == end + 1650,
                  "dialogue pause must follow the sample");
        }
        check(found, "dialogue cue missing");
    }
    e.load(e.labels.at("trvyscrb.sct"));
    e.tick(0);
    auto ship = std::find_if(e.sprites.begin(), e.sprites.end(), [](auto &s) { return s.travel == 12375; });
    check(ship != e.sprites.end() && ship->last - ship->first == 2, "ship animation sequence");
    check(disc.image("cubicon/shiplv1.bbm").frames.size() == 1, "static frame isolation");
    // The leading red pixel moved left by 112 pixels in 6,922 ms in DOSBox.
    check(ship->displacement(ship->dx, 11770) - ship->displacement(ship->dx, 4848) == -112, "ship velocity");
    e.tick(12375);
    check(std::any_of(e.sprites.begin(), e.sprites.end(), [](auto &s) { return s.travel == 3960; }),
          "ship second movement");
    e.load(e.labels.at("cubelea3.sct"));
    e.tick(e.now + 6500);
    check(std::any_of(e.sprites.begin(), e.sprites.end(), [](auto &s) { return s.travel == 16335; }),
          "Cubicon departure");
    {
        Engine band(disc);
        band.load(band.labels.at("musitron.sct"));
        band.tick(0);
        auto walker = std::find_if(band.sprites.begin(), band.sprites.end(), [](auto &s) { return s.dx == 220; });
        check(walker != band.sprites.end() && walker->stride == 3 && walker->travel == 2640, "walking animation");
        check(walker->displacement(220, 164) == 0 && walker->displacement(220, 165) == 27 &&
                  walker->displacement(220, 1650) == 274,
              "fixed point walk");
        for (auto [flag, when] :
             std::array<std::pair<const char *, int>, 3>{{{"th_in", 2640}, {"dc_in", 4290}, {"sp_in", 6600}}})
        {
            band.tick(when - 1);
            check(!band.local.contains(flag), "early arrival");
            band.tick(when);
            check(band.local.contains(flag), "arrival switch");
        }
    }
    int count = 0;
    e.play = [&](const Sample &s) {
        check(s.rate >= 4000 && !s.pcm.empty(), "empty voice");
        ++count;
    };
    auto &a = e.activity;
    auto advance = [&](int ms) {
        e.tick(e.now + ms);
        e.render();
    };
    auto enter = [&](const std::string &id) {
        e.load(e.labels.at(id + ".app"));
        advance(500);
    };
    auto tap = [&](int x, int y) {
        e.click(x, y);
        advance(100);
    };
    enter("puzzle");
    tap(212, 32);
    check(a.grid == 1 && a.tiles[0] == 0 && a.selected < 0, "intact puzzle preview");
    for (auto color : e.rgb)
        check(std::find(e.palette.begin(), e.palette.begin() + 16, color) != e.palette.begin() + 16,
              "puzzle sprite outside scene palette");
    for (int n = 2; n <= 4; ++n)
    {
        tap(112, 65 + (n - 2) * 90);
        check(a.grid == n, "puzzle dimension");
        int size = 300 / n;
        check(e.rgb[80 * 640 + 170 + size] == 0 && e.rgb[80 * 640 + 169 + size] == 0, "tile borders");
        tap(170 + size, 7 + size);
        check(a.selected == n + 1, "tile boundary");
        tap(170 + size, 7 + size);
        auto tile = [&](int i) { tap(170 + (i % n) * size + size / 2, 7 + (i / n) * size + size / 2); };
        for (int i = 0; i < n * n; i++)
            if (a.tiles[i] != i)
            {
                int j = int(std::find(a.tiles.begin(), a.tiles.end(), i) - a.tiles.begin());
                tile(i);
                tile(j);
            }
        check(a.solved >= 0, "could not solve puzzle");
        advance(400);
    }
    tap(518, 65);
    check(a.choice == 1 && a.grid == 1 && a.solved < 0 && a.selected < 0, "new picture preview");
    enter("music");
    tap(538, 198);
    tap(22, 398);
    tap(51, 340);
    tap(100, 420);
    tap(538, 198);
    check(a.recordingData.size() == 3 && !a.recording, "key recording");
    int before = count;
    tap(546, 250);
    advance(1000);
    check(count == before + 3, "key replay");
    tap(538, 198);
    tap(512, 93);
    tap(100, 420);
    tap(538, 198);
    tap(310, 80);
    int playback = e.now;
    tap(546, 250);
    advance(700);
    check(a.instrument == 2 && a.noteVoice == 1 && a.noteTime == playback + a.recordingData.front().start,
          "replay must use the recorded instrument and scheduled time");
    for (int i = 0; i < 19; i++)
    {
        tap(360, 230);
        advance(750);
        check(!a.song.empty() && a.book == i, "songbook");
    }
    enter("crane");
    auto moveCrane = [&](int x) {
        int steps = std::abs(x - a.craneX) / 4;
        for (int i = 0; i < steps; ++i)
        {
            e.click(x > a.craneX ? 250 : 140, 406);
            e.tick(e.now + 55);
        }
        advance(150);
        check(a.craneX == x, "crane alignment");
    };
    tap(325, 287);
    tap(455, 414);
    check(!a.blueprint && !a.crane && a.held < 0, "no teleport or blueprint skip");
    for (int i = 1; i <= 13; ++i)
    {
        tap(550, 363);
        check(a.blueprint == i % 13, "forward blueprint corner");
    }
    tap(370, 363);
    check(a.blueprint == 12, "previous blueprint corner");
    tap(550, 363);
    tap(185, 438);
    moveCrane(300);
    tap(185, 438);
    check(a.blocks.size() == 1 && a.blocks[0].shape == 6 && a.blocks[0].column == 7, "crane transfer");
    moveCrane(20);
    tap(185, 438);
    moveCrane(320);
    tap(185, 438);
    check(a.stackHeight(7) == 2, "half-width overlap");
    moveCrane(300);
    tap(185, 438);
    check(a.held < 0, "cannot lift a supporting block");
    moveCrane(320);
    tap(185, 438);
    moveCrane(400);
    tap(185, 438);
    check(a.stackHeight(7) == 1 && a.stackHeight(12) == 1, "crane relocation");
    tap(603, 371);
    check(a.blocks.empty(), "crane demolition");
    // Arrow assembled in the original using only the joystick and magnet.
    for (auto [source, target] : std::array<std::pair<int, int>, 3>{{{180, 440}, {60, 420}, {100, 460}}})
    {
        moveCrane(source);
        tap(206, 440);
        moveCrane(target);
        tap(180, 440);
        advance(600);
    }
    check(a.blocks.size() == 3 && a.blocks[0].shape == 2 && a.blocks[0].row == 0 && a.blocks[1].shape == 3 &&
              a.blocks[1].row == 1 && a.blocks[2].shape == 1 && a.blocks[2].row == 1,
          "blueprint arrow");
    enter("crane");
    tap(190, 440);
    advance(500);
    for (int i = 0; i < 65; ++i)
    {
        e.click(250, 406);
        e.tick(e.now + 55);
    }
    check(a.craneX == 280 && a.crane == 6 && a.held == 6, "crane travel");
    advance(150);
    tap(180, 440);
    check(a.stackHeight(6) == 1 && a.joystick == 1, "crane release");
    enter("scaler");
    for (int i = 0; i < 4; i++)
    {
        tap(190 + i * 80, 438);
        tap(365, 300);
        check(a.animal == i && a.level == 1, "scale up");
        tap(250, 300);
        check(a.level == 0, "scale down");
    }
    for (int i = 0; i < 110; ++i)
        tap(365, 300);
    check(a.level == 100, "scale limit");
    tap(190, 438);
    check(a.level == 100 && a.animal == 0, "changing dinosaurs preserves the scale");
    for (int i = 0; i < 37; ++i)
        tap(250, 300);
    check(a.level == 63, "reverse scale");
    enter("xxxclock");
    tap(325, 384);
    int start = a.clockMinutes(e.now);
    advance(61000);
    check(a.clockMinutes(e.now) == start, "clock stop");
    tap(407, 378);
    advance(900);
    check(a.clockMinutes(e.now) == (start + 18) % 1440, "fast clock");
    tap(225, 380);
    advance(900);
    check(a.clockMinutes(e.now) == start, "reverse clock");
    tap(325, 384);
    for (int i = 0; i < 3; ++i)
    {
        tap(201 + i * 24, 435);
        auto pixel = e.rgb[200 * 640 + 235];
        tap(425, 440);
        check(a.dial == i + 1 && a.face == i + 1 && e.rgb[200 * 640 + 235] != pixel, "clock face");
    }
    {
        Activity watch;
        watch.enter("xxxclock.app", 0, 350);
        int time = 0;
        auto point = [&](int x, int y) { watch.click(disc, {}, x, y, time); };
        point(319, 150);
        check(watch.grabbed == Activity::Hand::Alarm, "select alarm hand");
        point(400, 216);
        check(watch.alarmMinute == 180 && !watch.dragging(), "alarm at three");
        point(240, 170);
        point(319, 130);
        check(watch.minutes == 360, "minute hand carries into next hour");
        point(319, 280);
        point(400, 216);
        check(watch.minutes == 180, "set hour hand");
        int rings = 0;
        Play count = [&](const Sample &) { ++rings; };
        for (int i = 0; i < 3; ++i)
        {
            point(298 + i * 27, 420);
            check(watch.alarm == i, "select alarm sound");
            point(405, 380);
            watch.tick(disc, count, time + 719 * 55);
            check(rings == 2 * i, "alarm not early");
            watch.tick(disc, count, time + 721 * 55);
            time += 722 * 55;
            watch.tick(disc, count, time);
            check(rings == 2 * i + 1, "one alarm on forward crossing");
            point(222, 380);
            time += 2 * 55;
            watch.tick(disc, count, time);
            check(rings == 2 * i + 2, "reverse crossing");
        }
        point(320, 445);
        watch.tick(disc, count, time + 1441 * 55);
        check(watch.alarm == 3 && rings == 6, "disable alarm");
    }
    {
        Engine clock(disc);
        clock.localMinute = 1439;
        Session saved{e.labels.at("xxxclock.app")};
        clock.load(saved.start);
        clock.tick(0);
        saved.send(clock, 405, 380);
        clock.tick(54);
        check(clock.activity.clockMinutes(clock.now) == 1439, "clock tick boundary");
        clock.tick(55);
        check(clock.activity.clockMinutes(clock.now) == 0, "clock midnight");
        clock.tick(1000);
        clock.render();
        check(clock.activity.clockMinutes(clock.now) == 17, "midnight rollover");
        std::stringstream data;
        saved.write(data, clock);
        Engine restored(disc);
        restored.localMinute = 123;
        saved.restore(data, restored);
        check(restored.localMinute == 1439 && restored.rgb == clock.rgb, "clock replay");
    }
    {
        Engine sky(disc);
        sky.localMinute = 480;
        sky.load(sky.labels.at("xxxclock.app"));
        sky.tick(0);
        sky.render();
        auto day = sky.rgb;
        sky.activity.minutes = 1334;
        sky.render();
        check(day[100 * 640 + 4] != sky.rgb[100 * 640 + 4], "sunrise at left edge");
    }
    enter("turvy");
    check(a.previousDir == 2 && a.dir == 0 && a.turn == a.since, "opening fall from floor to ceiling");
    advance(599);
    auto beforeStep = e.rgb;
    advance(1);
    check(beforeStep != e.rgb, "gravity animation step");
    advance(1800);
    auto settled = e.rgb;
    advance(1000);
    check(settled == e.rgb, "gravity landing must hold");
    for (int pet : {237, 375})
    {
        tap(pet, 266);
        for (int i : {1, 2, 3, 0, 2, 1, 3, 2, 0, 3, 1, 0})
        {
            int x[] = {320, 348, 320, 294}, y[] = {191, 222, 253, 222};
            tap(x[i], y[i]);
            check(a.dir == i && a.animal == (pet == 375), "gravity direction and character");
            advance(1900);
        }
    }
    enter("pinball");
    tap(550, 438);
    check(a.shots == 4 && a.firing && a.launching && a.px == 464, "launch lane");
    Activity fine = a;
    Activity flipped = a;
    flipped.click(disc, {}, 418, 375, e.now);
    flipped.tick(disc, {}, e.now + 200);
    advance(200);
    check(a.py == flipped.py && a.vy == flipped.vy, "flipper cannot redirect a distant ball");
    int contact = flipped.launchTime + 11850;
    flipped.tick(disc, {}, contact);
    check(int(flipped.px) == 354 && int(flipped.py) == 395, "approach to flipper");
    flipped.click(disc, {}, 418, 375, contact);
    flipped.tick(disc, {}, contact + 110);
    check(int(flipped.px) == 369 && int(flipped.py) == 251 && flipped.score == 4930, "flipper to rail");
    flipped.tick(disc, {}, contact + 770);
    check(int(flipped.px) == 248 && int(flipped.py) == 43 && flipped.score == 4935, "flipper to ceiling");
    // Captured Windows 3.1 ball centers with the title-bar offset removed.
    // The guest and host clocks differ by less than two simulation ticks.
    for (auto [ms, x, y, points] : std::array<std::array<int, 4>, 16>{{{462, 464, 425, 0},
                                                                       {1166, 377, 108, 10},
                                                                       {1666, 228, 61, 210},
                                                                       {2259, 348, 58, 220},
                                                                       {3384, 349, 101, 225},
                                                                       {4650, 202, 361, 230},
                                                                       {6931, 183, 349, 2470},
                                                                       {9025, 284, 299, 3685},
                                                                       {11337, 347, 413, 3720},
                                                                       {13400, 229, 316, 4745},
                                                                       {15509, 247, 315, 6765},
                                                                       {17619, 304, 317, 9165},
                                                                       {19884, 346, 406, 9200},
                                                                       {21978, 242, 244, 10220},
                                                                       {24087, 378, 346, 10240},
                                                                       {28478, 323, 410, 11505}}})
    {
        bool found = false;
        while (e.now - a.launchTime < ms + 100)
        {
            e.tick(e.now + 5);
            if (std::abs(a.last - a.launchTime - ms) <= 100 && int(a.px) == x && int(a.py) == y && a.score == points)
                found = true;
        }
        check(found, "pinball trajectory or score");
    }
    for (int i = 0; i < 300 && a.firing; i++)
        advance(200);
    check(!a.firing && a.score == 11530 && a.px > 300 && a.px < 350 && std::abs(a.last - a.launchTime - 30212) < 100,
          "pinball scoring and drain");
    for (int ms = fine.last + 17; ms < e.now; ms += 17)
        fine.tick(disc, {}, ms);
    fine.tick(disc, {}, e.now);
    check(fine.score == a.score && fine.last == a.last && fine.px == a.px, "pinball simulation cadence");
    int expectedShots = 4;
    for (int total : {17765, 23265, 42850, 59165})
    {
        advance(1500);
        tap(550, 438);
        check(a.firing && a.shots == --expectedShots, "next pinball launch");
        advance(50000);
        check(a.score == total && !a.firing, "pinball cumulative score");
    }
    tap(550, 438);
    check(a.score == 0 && a.shots == 4 && a.launching, "new pinball round");
    enter("pinball");
    tap(270, 350);
    check(a.object == 0, "select bumper");
    tap(220, 300);
    check(a.object == -1 && a.bumpers[0].x == 196 && a.bumpers[0].y == 273, "retain bumper pickup offset");
    tap(550, 438);
    advance(2000);
    tap(220, 300);
    double pausedX = a.px, pausedY = a.py;
    advance(500);
    check(a.object == 0 && pausedX == a.px && pausedY == a.py, "moving bumper pauses simulation");
    tap(270, 350);
    check(a.object == -1 && (pausedX != a.px || pausedY != a.py), "dropping bumper resumes simulation");
    enter("slides");
    check(nearestInk(e.palette, 0x737373) == 9, "six-bit thumbnail color match");
    tap(94, 50);
    tap(60, 150);
    check(a.slides.empty(), "filmstrip gutter");
    tap(62, 109);
    check(a.slides == std::vector<int>{6}, "second row of filmstrip");
    tap(100, 252);
    tap(44, 50);
    tap(44, 50);
    check(a.slides.size() == 1 && a.slideDuration() == 6000 && a.track == 5, "filmstrip selection");
    for (int i = 0; i < 6; ++i)
        tap(44 + i * 93, 50);
    check(a.slides.size() == 6, "slide selection");
    std::set<std::string> songs;
    for (int i = 0; i < 6; i++)
    {
        tap(500, 390);
        check(a.slideshow >= 0 && e.disc->files.contains(e.music), "slide soundtrack");
        songs.insert(e.music);
        advance(40000);
        check(e.music.empty(), "soundtrack stop");
        tap(155, 340);
    }
    check(songs.size() == 6, "slide music selection");
    tap(500, 390);
    check(a.slideshow >= 0, "slide playback");
    advance(4000);
    tap(320, 240);
    check(a.slideshow >= 0, "background click during playback");
    tap(598, 428);
    check(e.music.empty(), "stop button");
    tap(90, 247);
    check(a.slides.size() == 5 && a.slideshow < 0, "slide removal");
    tap(44, 50);
    check(a.slides.back() == 0 && a.slides.front() == 1, "move a slide to the end");
    tap(379, 432);
    check(a.slideDuration() == 5000, "slideshow speed");
    std::cout << "8 activity input checks passed, " << count << " audio events\n";
    return 0;
}
catch (std::exception &err)
{
    std::cerr << err.what() << "\n";
    return 1;
}
