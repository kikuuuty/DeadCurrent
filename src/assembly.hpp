#pragma once
#include "presentation.hpp"
namespace dc {
// A part's assembly order supplies a stable motion-history key. Local +Z is forward.
struct Assembly {
    Visuals &out;
    V origin;
    Frame basis;
    float scale;
    uint64_t key;
    bool firstPerson;
    Frame orient(Frame f) const { return {basis.apply(f.r), basis.apply(f.u), basis.apply(f.f)}; }
    void put(Mesh m, V p, V size, V color, int mat = Steel, Frame f = {}, float glow = 0, float tag = 0) {
        auto obj = part(m, origin + basis.apply(p * scale), size * scale, color, mat, glow, orient(f), tag);
        obj.i.params.z = firstPerson ? 1.f : 0.f;
        obj.i.params.w = 1;
        out.keys.push_back(++key);
        out.dynamic.push_back(obj);
    }
    void strut(V a, V b, float w, float h, V color, Mesh m = Mesh::Tube, int mat = Steel) {
        put(m, (a + b) * .5f, {w, h, len(b - a)}, color, mat, axes(b - a));
    }
    void label(V p, const char *words, float h, V color, Frame f = {}) {
        for (int i = 0; words[i]; i++)
            if (words[i] != ' ')
                put(Mesh::Box, p + f.r * (i * h * .43f), {h * .79f, h, .001f}, color, Letter, f, .02f,
                    (float)words[i]);
    }
};
void patrolModel(Visuals &, const Enemy &, float alpha);
void toolModel(Visuals &, const Game &, float alpha);
} // namespace dc
