#pragma once
#include "archive.hpp"
#include <array>
#include <bit>
#include <cmath>

namespace jeep
{
struct PinTable
{
    struct Point
    {
        int x, y;
        auto operator<=>(const Point &) const = default;
    };
    struct Shape
    {
        int points = 0;
        double bounce = 0;
        bool jet = false;
        std::vector<Point> hull;
    };
    std::array<Shape, 24> shapes;
    static constexpr double angle = 0.3926875;
    static int cross(Point a, Point b, Point p)
    {
        return (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
    }
    // Expand each obstacle by the ball radius. This reduces the sweep to
    // intersecting the path of the ball's center with a convex outline.
    static std::vector<Point> outline(std::vector<Point> vertices, int radius)
    {
        std::vector<Point> cloud;
        for (auto p : vertices)
            for (int k = 1; k <= 16; k++)
                cloud.push_back({int(p.x - radius * std::sin(angle * k)), int(p.y + radius * std::cos(angle * k))});
        std::sort(cloud.begin(), cloud.end());
        std::vector<Point> hull;
        for (int side = 0; side < 2; ++side)
        {
            size_t base = hull.size();
            for (auto p : cloud)
            {
                while (hull.size() >= base + 2 && cross(hull[hull.size() - 2], hull.back(), p) <= 0)
                    hull.pop_back();
                hull.push_back(p);
            }
            hull.pop_back();
            std::reverse(cloud.begin(), cloud.end());
        }
        return hull;
    }
    // Read only the initialized data segment of the Win16 NE file.
    // The supported edition has 24 fixed-size records before the board bounds.
    explicit PinTable(Bytes file)
    {
        auto bad = []() { throw std::runtime_error("unsupported pinball table"); };
        size_t ne = u32(file, 60);
        if (u16(file, ne) != 0x454e)
            bad();
        size_t index = u16(file, ne + 14), shift = u16(file, ne + 50);
        if (!index || index > u16(file, ne + 28) || shift > 16)
            bad();
        size_t segment = ne + u16(file, ne + 34) + 8 * (index - 1);
        if (!(u16(file, segment + 4) & 1))
            bad();
        auto data = slice(file, size_t(u16(file, segment)) << shift, u16(file, segment + 2));
        if (u16(data, 0x368e) != 168 || u16(data, 0x3692) != 475)
            bad();
        for (size_t i = 0; i < shapes.size(); ++i)
        {
            auto record = slice(data, 0xcec + i * 444, 444);
            auto &s = shapes[i];
            int kind = u16(record, 94), radius = 12 + int16_t(u16(record, 98));
            s.points = u16(record, 96);
            s.bounce = std::bit_cast<double>(uint64_t(u32(record, 100)) | (uint64_t(u32(record, 104)) << 32));
            if (!(s.bounce > 0 && s.bounce <= 1) || s.points > 1000 || radius <= 0 || radius > 64 ||
                kind != (i < 8 ? 20 : 0))
                bad();
            s.jet = kind == 20;
            std::vector<Point> vertices;
            if (s.jet)
            {
                for (int j = 0; j < 16; j++)
                    s.hull.push_back({int(radius * std::cos(angle * j)), int(radius * std::sin(angle * j))});
                continue;
            }
            else
                for (size_t j = 108; j < 172; j += 4)
                {
                    int x = u16(record, j), y = u16(record, j + 2);
                    if (x == 65535)
                        break;
                    if (x > 640 || y > 480)
                        bad();
                    vertices.push_back({x, y});
                }
            if (vertices.size() < 2)
                bad();
            s.hull = outline(vertices, radius);
        }
    }
};
} // namespace jeep
