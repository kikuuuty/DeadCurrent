#pragma once
#include "math.hpp"
namespace dc {
enum class Mesh : int { Box, Tube, Ball, Bevel, Casting, Ring, Vane, Plate,
    ArcShroud, RifleSpine, ScatterSpine, MagShoe, StockWeb, SightWindow, HeatCage, Brake, GripSkin,
    Carapace, Visor, Bellows, Femur, Greave, Talon, Mantlet, Horn, Dish,
    Haunch, Portal, RibRoof, Volute, Diffuser, FlightCase, FieldSleeve, GuardHoop, WebHaunch, ReturnBend, Compressor, Count };
enum Surface : int { Steel, Concrete, Paint, Grate, Lamp, Warning, Rubber, Glass, Letter, Canvas, Enamel, CompressorFinish };
// Instance ABI shared with HLSL. Axes include scale; old transform is used for motion.
struct Instance {
    F4 x, y, z, p, oldX, oldY, oldZ, oldP, tint, params;
};
struct Part {
    Mesh mesh;
    Instance i;
};
inline Part part(Mesh mesh, V p, V size, V tint, int mat = Steel, float glow = 0, Frame a = {}, float tag = 0) {
    Instance i{};
    i.x = i.oldX = {a.r * size.x, 0};
    i.y = i.oldY = {a.u * size.y, 0};
    i.z = i.oldZ = {a.f * size.z, 0};
    i.p = i.oldP = {p, 0};
    i.tint = {tint, glow};
    i.params = {(float)mat, tag, 0, 0};
    return {mesh, i};
}
struct Light {
    F4 pos, color, dir;
}; // radius, intensity, spotlight cosine (-1 = omni)
struct Solid {
    V lo, hi;
    int material = Steel;
};
struct SurfaceHit { V normal{}; int material=Steel; };
struct Body {
    V p{}, v{};
    float radius = .38f, height = 1.8f;
    bool ground = false;
};
struct World {
    std::vector<Part> scenery, glass;
    std::vector<Solid> solids;
    std::vector<Light> lights;
    std::vector<V> starts, supplies, cover;
    static constexpr int nx = 43, nz = 51;
    std::array<float, nx * nz> nav{};
    std::vector<Solid> visionBlocks;
    std::vector<Solid> wallSkins;
    World();
    void dressPumpHall();
    float ray(V p, V d, float maxD, SurfaceHit *hit=nullptr) const;
    bool sight(V a, V b) const {
        float n = len(b - a);
        return ray(a, unit(b - a), n) >= n - .02f;
    }
    void move(Body &body, float dt) const;
    int node(V p) const;
    V point(int n) const;
    std::vector<V> path(V a, V b) const;
    std::vector<V> path(V a,V b,const std::array<float,nx*nz>* risk)const;
    bool visualLine(V a,V b)const;
};
} // namespace dc
