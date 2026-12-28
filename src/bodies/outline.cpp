#include "bodies/outline.h"

#include <mapbox/earcut.hpp>

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>

namespace mote::detail {

namespace {

// Directions: +x, +y, -x, -y. The next one, (k + 1) % 4, is a left turn as y grows
// downwards: the set cells are on the left of every edge.
constexpr std::array<int, 4> dx = { 1, 0, -1, 0 };
constexpr std::array<int, 4> dy = { 0, 1, 0, -1 };

/// A corner's bit for direction k.
constexpr unsigned bit(int k) noexcept
{
    return 1U << static_cast<unsigned>(k);
}

/// How far a ring through a corner where cells touch only diagonally is pulled into the
/// cell it goes round: more than Box2D's slop (0.05 cells, design 0005, D3), so the two
/// rings' points stay apart, and little enough not to show.
constexpr float saddle_pull = 0.1f;

float distance2_to_segment(const Point &p, const Point &a, const Point &b) noexcept
{
    const float vx = b.x - a.x;
    const float vy = b.y - a.y;
    const float wx = p.x - a.x;
    const float wy = p.y - a.y;
    const float length2 = vx * vx + vy * vy;
    float t = length2 > 0 ? (wx * vx + wy * vy) / length2 : 0.0f;
    t = std::fmax(0.0f, std::fmin(1.0f, t));
    const float ex = wx - t * vx;
    const float ey = wy - t * vy;
    return ex * ex + ey * ey;
}

/// Marks the points of ring[first..last] (indices modulo the ring's size) that RDP keeps;
/// both ends are kept by the caller.
void rdp(const Ring &ring, std::size_t first, std::size_t last, float tolerance2,
         std::vector<bool> &keep)
{
    const std::size_t n = ring.size();
    std::vector<std::pair<std::size_t, std::size_t>> stack{ { first, last } };
    while (!stack.empty()) {
        const auto [a, b] = stack.back();
        stack.pop_back();
        float worst = -1;
        std::size_t at = a;
        for (std::size_t i = a + 1; i < b; ++i) {
            const float d = distance2_to_segment(ring[i % n], ring[a % n], ring[b % n]);
            if (d > worst) {
                worst = d;
                at = i;
            }
        }
        if (worst > tolerance2) {
            keep[at % n] = true;
            stack.emplace_back(a, at);
            stack.emplace_back(at, b);
        }
    }
}

} // namespace

// One piece, so it reads in the order of the trace: mark the edges, then follow each ring.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
std::vector<Ring> outline(std::span<const std::uint8_t> mask, int width, int height)
{
    const auto set = [&](int x, int y) {
        return x >= 0 && y >= 0 && x < width && y < height
                && mask[static_cast<std::size_t>(y * width + x)] != 0;
    };
    const int stride = width + 1;
    const auto vertex = [stride](int x, int y) { return y * stride + x; };
    // Each corner's outgoing edges, a bit a direction; two only where cells touch
    // diagonally.
    std::vector<std::uint8_t> out(static_cast<std::size_t>(stride * (height + 1)));
    const auto add = [&](int x, int y, int k) {
        out[static_cast<std::size_t>(vertex(x, y))] |= static_cast<std::uint8_t>(bit(k));
    };
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (!set(x, y))
                continue;
            if (!set(x, y - 1))
                add(x, y, 0); // top, rightwards
            if (!set(x + 1, y))
                add(x + 1, y, 1); // right side, downwards
            if (!set(x, y + 1))
                add(x + 1, y + 1, 2); // bottom, leftwards
            if (!set(x - 1, y))
                add(x, y + 1, 3); // left side, upwards
        }
    }
    const std::vector<std::uint8_t> degree = out;

    std::vector<Ring> rings;
    for (int y0 = 0; y0 <= height; ++y0) {
        for (int x0 = 0; x0 <= width; ++x0) {
            while (out[static_cast<std::size_t>(vertex(x0, y0))] != 0) {
                const int k0 = std::countr_zero(out[static_cast<std::size_t>(vertex(x0, y0))]);
                Ring ring;
                int x = x0;
                int y = y0;
                int k = k0;
                out[static_cast<std::size_t>(vertex(x, y))] &= static_cast<std::uint8_t>(~bit(k));
                for (;;) {
                    x += dx[static_cast<std::size_t>(k)];
                    y += dy[static_cast<std::size_t>(k)];
                    const auto v = static_cast<std::size_t>(vertex(x, y));
                    const bool closing = x == x0 && y == y0;
                    // Left first, so a ring keeps round the cell it is on, then straight on,
                    // then right.
                    int next = -1;
                    for (const int turn : { 1, 0, 3 }) {
                        const int c = (k + turn) % 4;
                        if ((unsigned{ out[v] } & bit(c)) != 0 || (closing && c == k0)) {
                            next = c;
                            break;
                        }
                    }
                    if (next < 0)
                        break; // can't happen for a mask's edges; leave the ring open
                    if (next != k) {
                        Point p{ static_cast<float>(x), static_cast<float>(y) };
                        if (std::popcount(degree[v]) == 2) {
                            p.x += saddle_pull
                                    * static_cast<float>(dx[static_cast<std::size_t>((k + 1) % 4)]
                                                         - dx[static_cast<std::size_t>(k)]);
                            p.y += saddle_pull
                                    * static_cast<float>(dy[static_cast<std::size_t>((k + 1) % 4)]
                                                         - dy[static_cast<std::size_t>(k)]);
                        }
                        ring.push_back(p);
                    }
                    if (closing && next == k0)
                        break;
                    out[v] &= static_cast<std::uint8_t>(~bit(next));
                    k = next;
                }
                if (ring.size() >= 3)
                    rings.push_back(std::move(ring));
            }
        }
    }
    return rings;
}

Ring simplify(const Ring &ring, float tolerance, const std::function<bool(const Point &)> &pinned)
{
    const std::size_t n = ring.size();
    if (n <= 3)
        return ring;
    std::vector<bool> keep(n, false);
    std::vector<std::size_t> anchors;
    if (pinned) {
        for (std::size_t i = 0; i < n; ++i) {
            if (pinned(ring[i]))
                anchors.push_back(i);
        }
    }
    if (anchors.empty()) {
        // No pinned point: split the ring at its first point and the point farthest from it.
        std::size_t far = 0;
        float best = -1;
        for (std::size_t i = 1; i < n; ++i) {
            const float ex = ring[i].x - ring[0].x;
            const float ey = ring[i].y - ring[0].y;
            if (ex * ex + ey * ey > best) {
                best = ex * ex + ey * ey;
                far = i;
            }
        }
        anchors = { 0, far };
    }
    for (const std::size_t a : anchors)
        keep[a] = true;
    for (std::size_t i = 0; i < anchors.size(); ++i) {
        const std::size_t a = anchors[i];
        const std::size_t b = i + 1 < anchors.size() ? anchors[i + 1] : anchors[0] + n;
        rdp(ring, a, b, tolerance * tolerance, keep);
    }
    Ring result;
    for (std::size_t i = 0; i < n; ++i) {
        if (keep[i])
            result.push_back(ring[i]);
    }
    return result.size() >= 3 ? result : ring;
}

float signed_area2(const Ring &ring) noexcept
{
    float sum = 0;
    for (std::size_t i = 0; i < ring.size(); ++i) {
        const Point &a = ring[i];
        const Point &b = ring[(i + 1) % ring.size()];
        sum += a.x * b.y - b.x * a.y;
    }
    return sum;
}

std::vector<std::array<Point, 3>> triangulate(const std::vector<Ring> &rings)
{
    std::vector<std::vector<std::array<float, 2>>> polygon;
    std::vector<Point> points;
    for (const Ring &ring : rings) {
        auto &out = polygon.emplace_back();
        for (const Point &p : ring) {
            out.push_back({ p.x, p.y });
            points.push_back(p);
        }
    }
    const std::vector<std::uint32_t> indices = mapbox::earcut<std::uint32_t>(polygon);
    std::vector<std::array<Point, 3>> triangles;
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3)
        triangles.push_back({ points[indices[i]], points[indices[i + 1]], points[indices[i + 2]] });
    return triangles;
}

} // namespace mote::detail
