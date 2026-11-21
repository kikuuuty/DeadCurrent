#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include <limits>
namespace dc {
constexpr float pi = 3.14159265359f;
template <class T> T clamp(T v, T a, T b) {
    return std::clamp(v, a, b);
}
inline float sat(float v) {
    return clamp(v, 0.f, 1.f);
}
inline float mix(float a, float b, float t) {
    return a + (b - a) * t;
}
inline float decay(float speed, float dt) {
    return 1 - std::exp(-speed * dt);
}
struct V {
    float x{}, y{}, z{};
    V operator+(V b) const { return {x + b.x, y + b.y, z + b.z}; }
    V operator-(V b) const { return {x - b.x, y - b.y, z - b.z}; }
    V operator-() const { return {-x, -y, -z}; }
    V operator*(float k) const { return {x * k, y * k, z * k}; }
    V operator/(float k) const { return *this * (1 / k); }
    V &operator+=(V b) { return *this = *this + b; }
};
inline float dot(V a, V b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline V cross(V a, V b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float len(V a) {
    return std::sqrt(dot(a, a));
}
inline V unit(V a) {
    float n = len(a);
    return n > .00001f ? a / n : V{};
}
inline V flat(V a) {
    return {a.x, 0, a.z};
}
inline V lerp(V a, V b, float t) {
    return a + (b - a) * t;
}
inline V forward(float yaw, float pitch = 0) {
    return {std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
}
struct F4 {
    float x{}, y{}, z{}, w{};
    F4() = default;
    F4(float a, float b, float c, float d) : x(a), y(b), z(c), w(d) {}
    F4(V a, float d) : F4(a.x, a.y, a.z, d) {}
    V xyz() const { return {x, y, z}; }
};
struct Frame {
    V r{1, 0, 0}, u{0, 1, 0}, f{0, 0, 1};
    V apply(V p) const { return r * p.x + u * p.y + f * p.z; }
};
inline Frame axes(V f) {
    f = unit(f);
    V r = unit(cross({0, 1, 0}, f));
    if (len(r) < .1f)
        r = {1, 0, 0};
    return {r, cross(f, r), f};
}
inline Frame rotation(float yaw, float pitch = 0) {
    return axes(forward(yaw, pitch));
}
struct Rng {
    uint32_t state = 214013;
    uint32_t next() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }
    float f() { return (next() >> 8) * (1.f / 16777216.f); }
    float range(float a, float b) { return mix(a, b, f()); }
};
inline float rayBox(V p, V d, V lo, V hi, float limit) {
    float t0 = 0, t1 = limit;
    for (int i = 0; i < 3; i++) {
        float a = i == 0   ? p.x
                  : i == 1 ? p.y
                           : p.z,
              b = i == 0   ? d.x
                  : i == 1 ? d.y
                           : d.z,
              l = i == 0   ? lo.x
                  : i == 1 ? lo.y
                           : lo.z,
              h = i == 0   ? hi.x
                  : i == 1 ? hi.y
                           : hi.z;
        if (std::abs(b) < 1e-6f) {
            if (a < l || a > h)
                return limit;
            continue;
        }
        float s = (l - a) / b, t = (h - a) / b;
        if (s > t)
            std::swap(s, t);
        t0 = std::max(t0, s);
        t1 = std::min(t1, t);
        if (t1 < t0)
            return limit;
    }
    return t0;
}
inline float raySphere(V p, V d, V c, float r, float limit) {
    V q = c - p;
    float t = dot(q, d), h = r * r - dot(q, q) + t * t;
    if (h < 0)
        return limit;
    float a = t - std::sqrt(h);
    return a >= 0 && a < limit ? a : limit;
}
} // namespace dc
