#include "assembly.hpp"
namespace dc {
void Visuals::update(const Game &g, float alpha) {
    bool scenic = g.mode == Mode::Title || (g.mode == Mode::Settings && g.back == Mode::Title);
    camera = scenic ? Camera{{-11 + .4f * std::sin(g.time * .14f), 4.58f, -17.3f}, rotation(.15f, -.015f), .53f}
                    : Camera{g.eye() + (g.previousPosition - g.player.p) * (1 - alpha), g.camera(),
                             std::tan(g.cfg[Fov] * pi / 360) * mix(1, g.cfg[AdsZoom], g.aim)};
    if(!scenic&&g.observing())if(auto e=g.rival(g.watch)){camera.p=g.spectatorEye();
        camera.a=axes(e->b.p+V{0,e->b.height*.70f,0}+forward(e->yaw)*4-camera.p);camera.tanFov=.67f;}
    dynamic.clear();
    keys.clear();
    particles.clear();
    clouds.clear();
    lights = g.world.lights;
    Assembly rotor{*this, {1.4f, 10.15f, 24.17f}, {}, 1, 80ull << 16, false};
    for (int j = 0; j < 13; j++) {
        float a = j * 2 * pi / 13 + .17f * g.time;
        Frame f{{std::cos(a), -std::sin(a), 0}, {std::sin(a), std::cos(a), 0}, {0, 0, 1}};
        rotor.put(Mesh::Vane, f.u * 2.68f, {2.7f, 3.75f, .82f},
                  j % 4 ? V{.22f, .26f, .24f} : V{.40f, .29f, .15f}, Steel, f);
    }
    rotor.put(Mesh::Casting, {0, 0, -.36f}, {1.88f, 1.88f, 1.13f}, {.39f, .20f, .078f}, Paint);
    rotor.put(Mesh::Ring, {0, 0, -.88f}, {1.17f, 1.17f, .16f}, {.36f, .38f, .37f});
    Rng wind;
    wind.state = 58631;
    for (int j = 0; j < 76; j++) {
        float seed = wind.f(), v = wind.f(), age = std::fmod(g.time * (.16f + .12f * v) + seed, 1.f);
        V base = j % 3 ? V{-4.18f, 3.73f, .72f} : V{15.7f, 3.70f, 7.1f};
        V drift{age * (2.1f + v) + .36f * std::sin(seed * 48 + age * 3), age * (2.7f + v),
                age * (v - .4f) * 1.9f};
        particles.emplace_back(base + drift, -.10f - age * (.88f + v * .37f));
        particles.emplace_back(V{.47f, .55f, .55f}, .20f * std::sin(pi * age));
    }
    for (int j = 0; j < 85; j++) {
        V p{wind.range(-15, 15), wind.range(.4f, 10), wind.range(-22, 22)};
        p.x += .72f * std::sin(g.time * .31f + p.y);
        p.y += .37f * std::sin(g.time * .5f + p.z);
        particles.emplace_back(p, wind.range(.008f, .019f));
        particles.emplace_back(V{.67f, .47f, .22f}, .36f);
    }
    for (int j = 0; j < 11; j++) {
        float phase = std::fmod(g.time + j * .021f, 4.8f);
        if (phase > .44f)
            continue;
        particles.emplace_back(V{-7.43f, 12.7f, 7.2f} +
                                   V{(j % 4 - .7f) * phase, -5.8f * phase * phase, phase * (j % 5 - 2.f)},
                               .027f);
        particles.emplace_back(V{1, .31f, .055f}, 1 - phase / .44f);
    }
    for (const auto &e : g.enemies)
        patrolModel(*this, e, alpha);
    if(!scenic){
        for(size_t i=0;i<g.carry.cases.size();++i){
            const auto &c=g.carry.cases[i];
            float t=g.gameTime-c.at-(1-alpha)/120.f;
            if(t<0||t>.31f)continue;
            V p=c.p+c.v*t+V{0,-4.9f*t*t,0};
            Assembly shell{*this,p,rotation(c.spin*t,.7f+c.spin*t),1,(55ull+i)<<16,false};
            shell.put(Mesh::Tube,{}, {.014f,.014f,.042f},{.64f,.42f,.16f});
        }
    }
    if(!scenic&&g.rules==Rules::Royale&&g.gameTime>=Game::closeAt-5){
        float r=g.radius();for(int i=0;i<144;i++){float a=2*pi*i/144;float x=r*std::cos(a),z=r*std::sin(a);
            if(std::abs(x)>21||std::abs(z)>25)continue;
            int n=clamp((int)std::round(z)+World::nz/2,0,World::nz-1)*World::nx+clamp((int)std::round(x)+World::nx/2,0,World::nx-1);
            float y=std::max(0.f,g.world.nav[n])+.12f;
            particles.emplace_back(V{x,y,z},.082f);particles.emplace_back(V{.17f,.60f,1},.83f);
            if(!(i%4)){particles.emplace_back(V{x,y+.25f+std::fmod(g.gameTime*.74f+i*.17f,1.36f),z},.05f);particles.emplace_back(V{.14f,.53f,1},.52f);}}}
    for (size_t i = 0; i < g.items.size(); i++) {
        auto item = g.items[i];
        if (item.timer > 0)
            continue;
        V p = item.p + V{0, .71f + std::sin(g.time * 3 + i) * .095f, 0};
        Assembly pack{*this, p, rotation(g.time * 1.7f + i), 1, (10ull + i) << 16, false};
        V c = item.armor ? V{.08f, .76f, .98f} : V{.8f, .95f, .15f};
        pack.put(Mesh::FlightCase, {}, {.73f, .46f, .48f}, {.12f, .15f, .16f}, Enamel);
        for (int k : {-1, 1})
            pack.put(Mesh::Bevel, {k * .24f, 0, 0}, {.058f, .43f, .46f}, c, Lamp, {}, 1.5f);
        pack.put(Mesh::StockWeb, {0, .266f, 0}, {.043f, .094f, .29f}, c, Lamp, rotation(pi / 2), 1);
        lights.push_back({{p, 3.5f}, {c, 4}, {{0, -1, 0}, -1}});
    }
    if(!scenic)combatEffects(g,alpha);
    if (!scenic&&!g.observing())
        toolModel(*this, g, alpha);
    std::sort(clouds.begin(),clouds.end(),[&](const Cloud &a,const Cloud &b){
        return dot(a.pos.xyz()-b.pos.xyz(),camera.a.f)>0;
    });
}
} // namespace dc
