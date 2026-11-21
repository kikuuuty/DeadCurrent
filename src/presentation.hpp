#pragma once
#include "game.hpp"
#include <string>
namespace dc {
struct Camera {
    V p;
    Frame a;
    float tanFov;
};
struct Visuals {
    Camera camera;
    std::vector<Part> dynamic;
    std::vector<uint64_t> keys;
    std::vector<Light> lights;
    std::vector<F4> particles;
    struct Cloud { F4 pos, color, shape; };
    std::vector<Cloud> clouds;
    void combatEffects(const Game &g,float alpha);
    void muzzleFlash(V tip,Frame frame,int weapon,float strength,float seed);
    void update(const Game &g, float alpha = 1);
};
struct UIVertex {
    float x, y, u, v;
    F4 color;
};
struct UI {
    std::vector<UIVertex> vertices;
    int w = 1, h = 1, selected = 0, page = 0;
    float scale = 1;
    bool quit = false, displayChanged = false;
    void drawFrameRate(int fps);
    void build(const Game &g, int width, int height);
    void control(Game &g, int nav, int adjust, bool ok, bool cancel);
    int menuRow(const Game &g, int px, int py) const;
    void rect(float x, float y, float width, float height, F4 color);
    void text(float x, float y, float size, std::string_view s, F4 color);
    void quad(float x, float y, float w, float h, float u, float v, float du, float dv, F4 c);
};
} // namespace dc
