#include "model_shop.hpp"
#include <stdexcept>
#include <map>
namespace dc {
namespace {
struct P {
    float x, y;
    P operator+(P p) const { return {x + p.x, y + p.y}; }
    P operator-(P p) const { return {x - p.x, y - p.y}; }
    P operator*(float k) const { return {x * k, y * k}; }
};
float area(P a, P b) {
    return a.x * b.y - a.y * b.x;
}
P norm(P v) {
    float l = std::hypot(v.x, v.y);
    return v * (1 / std::max(.00001f, l));
}
using Loop = std::vector<P>;
// Input outlines are dimensionless. XYZ = front elevation; ZYX = side elevation.
// Counter-clockwise loops are offset at their mitres to form actual bevel faces.
struct Shop {
    std::vector<ModelVertex> &v;
    std::vector<uint32_t> &ix;
    void tri(V a, V b, V c) {
        V n = unit(cross(b - a, c - a));
        if (dot(n, n) < .5f)
            return;
        auto i = (uint32_t)v.size();
        v.insert(v.end(), {{a, n, 0, 0}, {b, n, 1, 0}, {c, n, 0, 1}});
        ix.insert(ix.end(), {i, i + 1, i + 2});
    }
    void quad(V a, V b, V c, V d) {
        tri(a, b, c);
        tri(a, c, d);
    }
    static void ccw(Loop &p) {
        float s = 0;
        for (size_t i = 0; i < p.size(); i++)
            s += area(p[i], p[(i + 1) % p.size()]);
        if (s < 0)
            std::reverse(p.begin(), p.end());
    }
    static Loop inset(const Loop &p, float r) {
        Loop out;
        for (size_t i = 0; i < p.size(); i++) {
            P a = norm(p[i] - p[(i + p.size() - 1) % p.size()]), b = norm(p[(i + 1) % p.size()] - p[i]),
              n0{-a.y, a.x}, n1{-b.y, b.x};
            float denom = std::max(.12f, 1.f + n0.x * n1.x + n0.y * n1.y);
            out.push_back(p[i] + (n0 + n1) * (r / denom));
        }
        return out;
    }
    static V pos(P p, float z, bool side) { return side ? V{-z, p.y, p.x} : V{p.x, p.y, z}; }
    void band(const Loop &a, float za, const Loop &b, float zb, bool side, bool reverse = false) {
        for (size_t i = 0; i < a.size(); i++) {
            size_t j = (i + 1) % a.size();
            V p = pos(a[i], za, side), q = pos(a[j], za, side), r = pos(b[j], zb, side),
              s = pos(b[i], zb, side);
            if (reverse)
                quad(s, r, q, p);
            else
                quad(p, q, r, s);
        }
    }
    void cap(const Loop &p, float z, bool side, bool back) {
        std::vector<size_t> ids;
        for (size_t i = 0; i < p.size(); i++)
            ids.push_back(i);
        while (ids.size() > 2) {
            bool ear = false;
            for (size_t k = 0; k < ids.size(); k++) {
                size_t a = ids[(k + ids.size() - 1) % ids.size()], b = ids[k], c = ids[(k + 1) % ids.size()];
                if (area(p[b] - p[a], p[c] - p[b]) <= 1e-7f)
                    continue;
                bool blocked = false;
                for (auto i : ids) {
                    if (i == a || i == b || i == c)
                        continue;
                    if (area(p[b] - p[a], p[i] - p[a]) >= 0 && area(p[c] - p[b], p[i] - p[b]) >= 0 &&
                        area(p[a] - p[c], p[i] - p[c]) >= 0) {
                        blocked = true;
                        break;
                    }
                }
                if (blocked)
                    continue;
                tri(pos(p[back ? c : a], z, side), pos(p[b], z, side), pos(p[back ? a : c], z, side));
                ids.erase(ids.begin() + k);
                ear = true;
                break;
            }
            if (!ear)
                throw std::runtime_error("Invalid model outline");
        }
    }
    void blank(Loop p, float bevel, bool side = true, float lo = -.5f, float hi = .5f) {
        ccw(p);
        auto q = inset(p, bevel);
        float h = std::min((hi - lo) * .25f, bevel * 1.8f);
        band(q, lo, p, lo + h, side);
        band(p, lo + h, p, hi - h, side);
        band(p, hi - h, q, hi, side);
        cap(q, lo, side, true);
        cap(q, hi, side, false);
    }
    // Cut-through opening with a chamfer on both inside lips, not a dark decal.
    void window(Loop p, Loop hole, bool side, float bevel, float lo = -.5f, float hi = .5f) {
        ccw(p);
        ccw(hole);
        auto q = inset(p, bevel), h = inset(hole, -bevel);
        float lip = std::min(.09f, (hi - lo) * .2f);
        band(q, lo, p, lo + lip, side);
        band(p, lo + lip, p, hi - lip, side);
        band(p, hi - lip, q, hi, side);
        band(h, lo, hole, lo + lip, side, true);
        band(hole, lo + lip, hole, hi - lip, side, true);
        band(hole, hi - lip, h, hi, side, true);
        band(q, hi, h, hi, side);
        band(h, lo, q, lo, side);
    }
    // Radial section coordinates: radius, axial station. Smooth around circumference,
    // sharply separated normals at the machined lips in the section.
    void lathe(Loop stations, int sides = 56, V offset = {}, V scale = {1, 1, 1}) {
        for (size_t j = 1; j < stations.size(); j++) {
            P a = stations[j - 1], b = stations[j];
            auto first = (unsigned)v.size();
            for (int i = 0; i <= sides; i++) {
                float u = (float)i / sides, ang = u * 2 * pi, cs = std::cos(ang), sn = std::sin(ang);
                V n = unit(V{(b.y - a.y) * cs / scale.x, (b.y - a.y) * sn / scale.y, (a.x - b.x) / scale.z});
                for (P r : {a, b})
                    v.push_back({offset + V{r.x * cs * scale.x, r.x * sn * scale.y, r.y * scale.z}, n, u, r.y});
            }
            for (int i = 0; i < sides; i++) {
                unsigned k = first + i * 2;
                ix.insert(ix.end(), {k, k + 2, k + 1, k + 1, k + 2, k + 3});
            }
        }
    }
    struct Station {
        float z, lower, upper, width, chin;
    };
    // Variable-width polygon sections with a keel, pitched brow and tucked chin.
    void shell(std::initializer_list<Station> list) {
        // A shared control cage is subdivided, not a collection of flat triangles.
        // Cap edges are backed by a second close loop so the end keeps its stamped lip.
        using Face = std::array<int, 4>;
        std::vector<V> pts;
        std::vector<Face> faces;
        auto ring = [&](std::array<V, 10> p) {
            int start = (int)pts.size();
            pts.insert(pts.end(), p.begin(), p.end());
            if (start)
                for (int k = 0; k < 10; k++) {
                    int j = (k + 1) % 10;
                    faces.push_back({start - 10 + k, start - 10 + j, start + j, start + k});
                }
        };
        unsigned row = 0;
        for (auto s : list) {
            float w = s.width * .5f, t = s.upper, b = s.lower, h = t - b, z = s.z;
            std::array<V, 10> p{{{0, b, z + s.chin},
                                 {w * .64f, b + h * .04f, z + s.chin},
                                 {w * .93f, b + h * .23f, z + s.chin * .7f},
                                 {w, b + h * .61f, z},
                                 {w * .74f, t - h * .07f, z},
                                 {0, t, z},
                                 {-w * .74f, t - h * .07f, z},
                                 {-w, b + h * .61f, z},
                                 {-w * .93f, b + h * .23f, z + s.chin * .7f},
                                 {-w * .64f, b + h * .04f, z + s.chin}}};
            auto tip = p;
            for (auto &v0 : tip)
                v0 = lerp(v0, {0, .5f * (t + b), z}, .10f);
            if (!row)
                ring(tip);
            ring(p);
            if (++row == list.size())
                ring(tip);
        }
        // Fan each closed end into quads meeting the center (ten-sided control polygon).
        int lastRing = (int)pts.size() - 10;
        for (int end : {0, 1}) {
            int start = end ? lastRing : 0;
            V centre{};
            for (int k = 0; k < 10; k++)
                centre += pts[start + k];
            int mid = (int)pts.size();
            pts.push_back(centre * .1f);
            for (int k = 0; k < 10; k += 2) {
                Face f = {start + k, start + k + 1, start + (k + 2) % 10, mid};
                if (!end)
                    std::reverse(f.begin(), f.end());
                faces.push_back(f);
            }
        }
        for (int pass = 0; pass < 2; pass++) {
            struct Edge {
                int a, b, op = -1, op2 = -1, point = -1;
            };
            std::map<std::pair<int, int>, Edge> edges;
            std::vector<V> cent(faces.size()), fs(pts.size()), rs(pts.size());
            std::vector<int> deg(pts.size());
            auto key = [](int x, int y) { return std::pair{std::min(x, y), std::max(x, y)}; };
            for (size_t i = 0; i < faces.size(); i++) {
                auto f = faces[i];
                for (auto k : f)
                    cent[i] += pts[k] * .25f;
                for (int j = 0; j < 4; j++) {
                    int x = f[j], y = f[(j + 1) % 4];
                    fs[x] += cent[i];
                    deg[x]++;
                    auto [it, added] = edges.try_emplace(key(x, y), Edge{x, y, (int)i});
                    if (!added)
                        it->second.op2 = (int)i;
                }
            }
            std::vector<V> next(pts.size());
            for (auto &[k, e] : edges) {
                V midpoint = (pts[e.a] + pts[e.b]) * .5f;
                rs[e.a] += midpoint;
                rs[e.b] += midpoint;
                e.point = (int)next.size();
                next.push_back(e.op2 < 0 ? midpoint : (midpoint * 2 + cent[e.op] + cent[e.op2]) * .25f);
            }
            for (size_t k = 0; k < pts.size(); k++) {
                float n = (float)deg[k];
                V smooth = (pts[k] * (n - 3) + (fs[k] + rs[k] * 2) / n) / n;
                next[k] = lerp(pts[k], smooth, .66f);
            }
            int first = (int)next.size();
            next.insert(next.end(), cent.begin(), cent.end());
            std::vector<Face> smooth;
            for (size_t i = 0; i < faces.size(); i++) {
                auto f = faces[i];
                for (int j = 0; j < 4; j++) {
                    int x = f[j];
                    smooth.push_back({x, edges.at(key(x, f[(j + 1) % 4])).point, first + (int)i,
                                      edges.at(key(x, f[(j + 3) % 4])).point});
                }
            }
            faces = std::move(smooth);
            pts = std::move(next);
        }
        std::vector<V> normals(pts.size());
        for (auto f : faces) {
            V n = cross(pts[f[2]] - pts[f[0]], pts[f[3]] - pts[f[1]]);
            for (int k : f)
                normals[k] += n;
        }
        unsigned base = (unsigned)v.size();
        for (size_t k = 0; k < pts.size(); k++)
            v.push_back({pts[k], unit(normals[k]), pts[k].x + .5f, pts[k].z + .5f});
        for (auto f : faces)
            ix.insert(ix.end(), {base + f[0], base + f[1], base + f[2], base + f[0], base + f[2], base + f[3]});
    }
};
} // namespace
void makeModel(Mesh m, std::vector<ModelVertex> &v, std::vector<uint32_t> &ix) {
    Shop s{v, ix};
    switch (m) {
    case Mesh::ArcShroud:
        s.shell({{-.50f, -.34f, .18f, .68f, 0},
                 {-.41f, -.45f, .43f, .98f, .035f},
                 {-.16f, -.42f, .50f, 1, 0},
                 {-.09f, -.23f, .39f, .88f, 0},
                 {.21f, -.22f, .40f, .84f, 0},
                 {.27f, -.31f, .43f, .99f, 0},
                 {.50f, -.19f, .31f, .85f, -.06f}});
        break;
    case Mesh::RifleSpine:
        s.blank({{-.50f, .10f},
                 {-.44f, .36f},
                 {-.15f, .36f},
                 {-.095f, .48f},
                 {.26f, .48f},
                 {.34f, .28f},
                 {.50f, .22f},
                 {.48f, -.11f},
                 {.20f, -.19f},
                 {.12f, -.43f},
                 {-.18f, -.43f},
                 {-.23f, -.19f},
                 {-.38f, -.14f},
                 {-.49f, -.29f}},
                .019f);
        break;
    case Mesh::ScatterSpine:
        s.shell({{-.50f, -.23f, .29f, .70f, 0},
                 {-.37f, -.47f, .42f, 1, 0},
                 {-.20f, -.46f, .44f, 1, 0},
                 {-.15f, -.30f, .34f, .92f, 0},
                 {.16f, -.26f, .37f, .89f, 0},
                 {.21f, -.33f, .48f, 1, 0},
                 {.38f, -.31f, .46f, .98f, 0},
                 {.49f, -.16f, .31f, .71f, -.04f}});
        break;
    case Mesh::MagShoe:
        s.blank({{-.47f, .50f},
                 {.31f, .50f},
                 {.32f, .23f},
                 {.38f, -.10f},
                 {.50f, -.40f},
                 {.39f, -.48f},
                 {-.31f, -.5f},
                 {-.43f, -.26f},
                 {-.49f, .17f}},
                .035f);
        break;
    case Mesh::StockWeb:
        s.window({{-.49f, -.44f}, {.31f, -.19f}, {.49f, .20f}, {.43f, .39f}, {-.38f, .49f}, {-.49f, .34f}},
                 {{-.34f, -.22f}, {.18f, -.055f}, {.34f, .17f}, {.27f, .22f}, {-.27f, .24f}, {-.34f, .16f}},
                 true, .022f);
        break;
    case Mesh::SightWindow:
        s.window({{-.44f, -.48f},
                  {.44f, -.48f},
                  {.50f, -.12f},
                  {.44f, .31f},
                  {.27f, .49f},
                  {-.27f, .49f},
                  {-.44f, .31f},
                  {-.5f, -.12f}},
                 {{-.33f, -.32f},
                  {.33f, -.32f},
                  {.37f, -.12f},
                  {.31f, .22f},
                  {.20f, .34f},
                  {-.20f, .34f},
                  {-.31f, .22f},
                  {-.37f, -.12f}},
                 false, .018f);
        break;
    case Mesh::HeatCage: {
        // Slotted sidewalls backed by the visible inner barrel; open top saddle.
        constexpr int count = 5;
        for (int k = 0; k < count; k++) {
            float x = -.50f + .20f * k;
            Loop outer{{x, -.34f}, {x + .20f, -.34f}, {x + .20f, .34f}, {x, .34f}};
            Loop hole{{x + .030f, -.21f}, {x + .151f, -.21f}, {x + .177f, .20f}, {x + .058f, .20f}};
            for (float sign : {-1.f, 1.f})
                s.window(outer, hole, true, .004f, sign * .446f - .047f, sign * .446f + .047f);
        }
        s.blank({{-.50f, .34f}, {.50f, .34f}, {.45f, .47f}, {-.44f, .47f}}, .012f, true, -.46f, .46f);
        s.blank({{-.50f, -.34f}, {-.42f, -.47f}, {.42f, -.47f}, {.50f, -.34f}}, .012f, true, -.46f, .46f);
        break;
    }
    case Mesh::Brake:
        s.lathe({{.22f, -.5f},
                 {.32f, -.5f},
                 {.37f, -.40f},
                 {.37f, -.31f},
                 {.34f, -.29f},
                 {.34f, -.23f},
                 {.46f, -.18f},
                 {.46f, .23f},
                 {.50f, .26f},
                 {.50f, .38f},
                 {.42f, .49f},
                 {.30f, .49f},
                 {.24f, .36f},
                 {.22f, -.5f}},
                32);
        break;
    case Mesh::GripSkin:
        s.blank({{-.48f, -.46f},
                 {-.31f, .46f},
                 {-.10f, .5f},
                 {.46f, .41f},
                 {.38f, .20f},
                 {.25f, -.04f},
                 {.13f, -.29f},
                 {.07f, -.45f},
                 {-.10f, -.5f}},
                .047f);
        break;
    case Mesh::Carapace:
        s.shell({{-.49f, -.12f, .16f, .50f, 0},
                 {-.33f, -.27f, .42f, .85f, .05f},
                 {-.09f, -.46f, .49f, 1, .07f},
                 {.13f, -.49f, .42f, .98f, .09f},
                 {.35f, -.32f, .27f, .80f, .08f},
                 {.48f, -.12f, .14f, .47f, -.05f}});
        break;
    case Mesh::Visor:
        s.shell({{-.49f, -.12f, .14f, .63f, 0},
                 {-.29f, -.34f, .45f, .91f, .02f},
                 {.01f, -.43f, .48f, 1, .09f},
                 {.24f, -.36f, .28f, .96f, .07f},
                 {.49f, .035f, .13f, .60f, -.17f}});
        break;
    case Mesh::Bellows: {
        Loop p{{.01f, -.5f}, {.37f, -.5f}};
        for (int j = 0; j < 8; j++) {
            float z = -.48f + j * .12f;
            p.insert(p.end(), {{.37f, z}, {.48f, z + .038f}, {.48f, z + .055f}, {.37f, z + .10f}});
        }
        p.insert(p.end(), {{.35f, .5f}, {.01f, .5f}});
        s.lathe(p, 32);
        break;
    }
    case Mesh::Femur:
        s.window({{-.49f, -.15f},
                  {-.33f, -.43f},
                  {.20f, -.29f},
                  {.50f, .11f},
                  {.43f, .41f},
                  {-.31f, .43f},
                  {-.50f, .21f}},
                 {{-.29f, -.02f},
                  {-.21f, -.18f},
                  {.10f, -.09f},
                  {.31f, .13f},
                  {.23f, .22f},
                  {-.18f, .21f},
                  {-.29f, .11f}},
                 true, .024f);
        break;
    case Mesh::Greave:
        s.shell({{-.5f, -.17f, .10f, .38f, 0},
                 {-.31f, -.30f, .21f, .55f, 0},
                 {.05f, -.40f, .46f, .89f, .06f},
                 {.32f, -.35f, .50f, 1, .04f},
                 {.49f, -.18f, .32f, .77f, -.07f}});
        break;
    case Mesh::Talon:
        s.shell({{-.48f, -.38f, .03f, .46f, 0},
                 {-.23f, -.47f, .43f, .96f, 0},
                 {.03f, -.50f, .46f, .90f, 0},
                 {.27f, -.50f, .09f, .65f, 0},
                 {.49f, -.43f, -.23f, .23f, 0}});
        break;
    case Mesh::Mantlet:
        s.shell({{-.50f, -.09f, .26f, .74f, .03f},
                 {-.30f, -.37f, .49f, 1, .10f},
                 {.12f, -.48f, .40f, .97f, .11f},
                 {.37f, -.42f, .23f, .71f, .08f},
                 {.49f, -.14f, .10f, .46f, -.08f}});
        break;
    case Mesh::Horn:
        s.lathe({{0, -.5f},
                 {.29f, -.5f},
                 {.36f, -.46f},
                 {.36f, -.36f},
                 {.32f, -.32f},
                 {.34f, .045f},
                 {.43f, .27f},
                 {.49f, .35f},
                 {.49f, .43f},
                 {.45f, .49f},
                 {.385f, .47f},
                 {.35f, .34f},
                 {.24f, .13f},
                 {.12f, .02f},
                 {0, .01f}},
                40);
        break;
    case Mesh::Dish:
        s.lathe({{0, -.5f},
                 {.14f, -.46f},
                 {.22f, -.23f},
                 {.36f, .05f},
                 {.49f, .36f},
                 {.49f, .48f},
                 {.46f, .50f},
                 {.34f, .19f},
                 {.18f, -.10f},
                 {0, -.17f}});
        break;
    case Mesh::Haunch:
        s.blank({{-.49f, -.5f},
                 {-.22f, -.5f},
                 {-.20f, -.20f},
                 {-.14f, .03f},
                 {-.04f, .16f},
                 {.09f, .24f},
                 {.33f, .30f},
                 {.50f, .32f},
                 {.50f, .47f},
                 {.28f, .49f},
                 {-.35f, .36f},
                 {-.49f, .22f}},
                .011f, false);
        break;
    case Mesh::Portal: {
        Loop p, h;
        constexpr int n = 22;
        for (int j = 0; j < n; j++) {
            float a = pi * j / (n - 1);
            p.push_back({.5f * std::cos(a), -.45f + .94f * std::sin(a)});
        }
        for (int j = n - 1; j >= 0; j--) {
            float a = pi * j / (n - 1);
            p.push_back({.435f * std::cos(a), -.45f + .79f * std::sin(a)});
        }
        s.blank(p, .008f, false);
        break;
    }
    case Mesh::RibRoof: {
        Loop p{{-.5f, -.47f}, {.5f, -.47f}, {.5f, -.30f}};
        for (int j = 3; j >= 0; j--) {
            float x = -.5f + j * .25f;
            p.insert(p.end(), {{x + .245f, -.26f}, {x + .074f, .47f}, {x + .036f, .47f}, {x + .011f, -.26f}});
        }
        p.push_back({-.5f, -.30f});
        s.blank(p, .002f, false);
        break;
    }
    case Mesh::Volute: { // The expanding spiral casing of the centrifugal pump. The outlet interrupts the
                         // circular silhouette.
        constexpr int n = 68, rings = 16;
        auto p = [](float a, float b) {
            float t = a / (2 * pi), r = .24f + .091f * t, k = .075f + .090f * t;
            return V{(r + k * std::cos(b)) * std::cos(a), (r + k * std::cos(b)) * std::sin(a),
                     .43f * std::sin(b) * (.57f + .43f * t)};
        };
        for (int j = 0; j < n; j++)
            for (int i = 0; i < rings; i++) {
                float a = j * 2 * pi / n, b = i * 2 * pi / rings, da = 2 * pi / n, db = 2 * pi / rings;
                s.quad(p(a, b), p(a + da, b), p(a + da, b + db), p(a, b + db));
            }
        break;
    }
    case Mesh::Diffuser:
        s.lathe({{.41f, -.50f},
                 {.49f, -.49f},
                 {.50f, -.39f},
                 {.48f, -.33f},
                 {.46f, -.29f},
                 {.445f, -.16f},
                 {.43f, .03f},
                 {.403f, .23f},
                 {.402f, .39f},
                 {.47f, .40f},
                 {.475f, .50f},
                 {.365f, .50f},
                 {.365f, .12f},
                 {.38f, -.18f},
                 {.40f, -.40f},
                 {.41f, -.50f}},
                96);
        break;
    case Mesh::FlightCase:
        s.shell({{-.5f, -.39f, .33f, .83f, 0},
                 {-.46f, -.48f, .44f, .98f, 0},
                 {-.37f, -.48f, .44f, .98f, 0},
                 {-.33f, -.43f, .39f, .91f, 0},
                 {.33f, -.43f, .39f, .91f, 0},
                 {.37f, -.48f, .44f, .98f, 0},
                 {.46f, -.48f, .44f, .98f, 0},
                 {.5f, -.39f, .33f, .83f, 0}});
        break;
    case Mesh::FieldSleeve: {
        // Bias-cut fabric accumulates diagonally at the wrist; folds flatten toward
        // the outer forearm instead of reading as repeating rubber hose rings.
        constexpr int n = 48, rows = 48;
        auto p = [](float a, float z) {
            float t = z + .5f;
            float fold = .047f * std::cos(27 * t + 2.4f * std::sin(a + .7f)) +
                         .031f * std::cos(48 * t - 1.6f * std::cos(2 * a));
            float r = .32f + .154f * std::sin(t * pi * .59f) + fold * std::sin(pi * t);
            return V{std::cos(a) * r, std::sin(a) * (r * .91f) + .049f * std::sin(t * pi), z};
        };
        unsigned first = (unsigned)v.size();
        for (int j = 0; j <= rows; j++)
            for (int k = 0; k <= n; k++) {
                float z = (float)j / rows - .5f, a = k * 2 * pi / n;
                V normal = unit(cross(p(a + .001f, z) - p(a - .001f, z), p(a, z + .001f) - p(a, z - .001f)));
                v.push_back({p(a, z), normal, (float)k / n, z + .5f});
            }
        for (int j = 0; j < rows; j++)
            for (int k = 0; k < n; k++) {
                unsigned a = first + j * (n + 1) + k, b = a + n + 1;
                ix.insert(ix.end(), {a, a + 1, b, b, a + 1, b + 1});
            }
        break;
    }
    case Mesh::GuardHoop:
        s.lathe({{.494f, -.5f}, {.5f, -.5f}, {.5f, .5f}, {.494f, .5f}, {.494f, -.5f}}, 96);
        break;
    case Mesh::WebHaunch: {
        Loop outer{{-.48f, -.49f}, {-.24f, -.49f}, {-.21f, -.16f}, {-.09f, .088f}, {.11f, .238f},
                   {.49f, .32f},   {.49f, .48f},   {.22f, .48f},   {-.37f, .34f},  {-.48f, .22f}};
        Loop hole{{-.417f, -.22f}, {-.34f, -.24f}, {-.30f, -.072f}, {-.16f, .16f},  {.064f, .292f},
                  {.31f, .357f},   {.32f, .397f},  {.17f, .396f},   {-.34f, .274f}, {-.417f, .16f}};
        s.window(outer, hole, false, .009f);
        break;
    }
    case Mesh::ReturnBend: {
        // Welded quarter-return with rolled beads. Both opening centers lie on
        // the same analytic centerline used to place its adjoining straight pipe.
        constexpr int rows = 52, n = 40;
        unsigned first = (unsigned)v.size();
        for (int j = 0; j <= rows; j++) {
            float t = (float)j / rows, a = t * pi * .5f;
            V centre{-.37f + .74f * (1 - std::cos(a)), -.37f + .74f * std::sin(a), 0};
            for (int k = 0; k <= n; k++) {
                float b = k * 2 * pi / n;
                V outward{std::cos(a) * std::cos(b), -std::sin(a) * std::cos(b), std::sin(b)};
                float bead = (j == 1 || j == rows - 1) ? .018f : (j % 13 == 0 ? .005f : 0);
                v.push_back({centre + outward * (.122f + bead), outward, t, (float)k / n});
            }
        }
        for (int j = 0; j < rows; j++)
            for (int k = 0; k < n; k++) {
                unsigned a = first + j * (n + 1) + k, b = a + n + 1;
                ix.insert(ix.end(), {a, b, a + 1, a + 1, b, b + 1});
            }
        break;
    }
    default:
        throw std::runtime_error("Missing authored mesh");
    }
}
} // namespace dc
