#pragma once
#include "engine.hpp"
namespace jeep
{
// A save stores input and elapsed game time. Replaying from the original
// entry point restores transient animation state without serializing assets.
struct Session
{
    struct Input
    {
        int when, x, y;
    };
    int start;
    std::vector<Input> events;
    void send(Engine &e, int x, int y)
    {
        events.push_back({e.now, x, y});
        if (x < 0)
            e.load(y);
        else
            e.click(x, y);
    }
    void write(std::ostream &out, const Engine &e) const
    {
        out << "JEEP2 " << start << " " << e.now << " " << events.size() << " " << e.localMinute << "\n";
        for (auto [ms, x, y] : events)
            out << ms << " " << x << " " << y << "\n";
        if (!out)
            throw std::runtime_error("save write");
    }
    void restore(std::istream &in, Engine &e)
    {
        std::string tag;
        int page = 0, end = 0, total = 0;
        if (!(in >> tag >> page >> end >> total) || (tag != "JEEP1" && tag != "JEEP2") || page < 0 ||
            page >= int(e.pages.size()) || end < 0 || end > 86400000 || total < 0 || total > 50000)
            throw std::runtime_error("save header");
        Session temp{page};
        Engine trial(*e.disc);
        if (tag == "JEEP2" && (!(in >> trial.localMinute) || trial.localMinute < 0 || trial.localMinute >= 1440))
            throw std::runtime_error("invalid session clock");
        trial.load(page);
        trial.tick(0);
        for (int i = 0; i < total; ++i)
        {
            int ms, x, y;
            if (!(in >> ms >> x >> y) || ms < trial.now || ms > end || x < -1 || x >= 640 || y < 0 ||
                y >= (x < 0 ? int(e.pages.size()) : 480))
                throw std::runtime_error("save event");
            trial.tick(ms);
            temp.send(trial, x, y);
        }
        trial.tick(end);
        trial.render();
        auto play = e.play;
        auto silence = e.silence;
        auto onEnter = e.onEnter;
        if (silence)
            silence();
        e = std::move(trial);
        e.play = play;
        e.silence = silence;
        e.onEnter = onEnter;
        *this = std::move(temp);
    }
};
} // namespace jeep
