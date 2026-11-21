#include "assembly.hpp"
namespace dc {
void Visuals::muzzleFlash(V tip,Frame frame,int weapon,float strength,float seed){
    float b=sat(strength);
    float reach=weapon==2?.30f:weapon==1?.19f:.125f;
    V tint=weapon==0?V{.41f,.75f,1}:V{1,.54f,.19f};
    // Short, overlapping lobes of incandescent gas; the white throat dies
    // before the cooler, wider exhaust. Positions extend along the actual bore.
    for(int i=0;i<4;++i){
        float u=i/3.f;
        float a=(seed*9+i*2.4f);
        V pos=tip+frame.apply({std::sin(a)*.020f*u,std::cos(a)*.018f*u,.015f+reach*u*(1.2f-.4f*b)});
        float radius=(.035f+u*.045f)*(weapon==2?1.4f:1.f)*(.48f+.52f*b);
        clouds.push_back({{pos,radius},{lerp(V{1,.98f,.89f},tint,u),b*(1-.32f*u)},
                          {std::fmod(seed*.17f+i*.27f,1.f),1-b,2.f,(1-b)*.065f}});
    }
    lights.push_back({{tip,weapon==2?6.f:4.7f},{tint,(weapon==2?26:17)*b*b},{{0,-1,0},-1}});
}
void Visuals::combatEffects(const Game &g, float alpha) {
    auto mesh = [&](Mesh m, V p, V scale, V color, int mat, float glow, Frame f) {
        dynamic.push_back(part(m, p, scale, color, mat, glow, f));
        keys.push_back(0);
    };
    auto streak = [&](V a, V b, float width, V color, float glow) {
        if (len(b - a) > .002f)
            mesh(Mesh::Tube, (a + b) * .5f, {width, width, len(b - a)}, color, Lamp, glow, axes(b - a));
    };
    for (auto &w : g.wrecks) {
        size_t first = dynamic.size();
        patrolModel(*this, w.rig, alpha);
        Frame base = rotation(w.rig.yaw), tilt = wreckTilt(w);
        auto tiltVec = [&](V d) { return tilt.apply({dot(base.r, d), d.y, dot(base.f, d)}); };
        V root = lerp(w.rig.previousPosition, w.rig.b.p, alpha);
        for (size_t j = first; j < dynamic.size(); ++j) {
            auto &i = dynamic[j].i;
            i.p = {root + tiltVec(i.p.xyz() - root) - V{0, .20f * eased(w.age / .79f), 0}, i.p.w};
            i.x = {tiltVec(i.x.xyz()), i.x.w};
            i.y = {tiltVec(i.y.xyz()), i.y.w};
            i.z = {tiltVec(i.z.xyz()), i.z.w};
            i.tint.w *= std::max(.04f, 1 - w.age * 3.4f);
        }
    }
    for (auto &b : g.bolts) {
        V d = unit(b.v), p = b.p - b.v * ((1 - alpha) / 120.f);
        float trail = clamp((2.1f - b.life) * 37, .045f, .63f);
        streak(p - d * trail, p, .027f, {.17f, .58f, .91f}, 4);
        streak(p - d * .11f, p, .059f, {.84f, .92f, 1}, 7);
        particles.emplace_back(p, .080f);
        particles.emplace_back(V{.19f, .49f, .92f}, .36f);
    }
    for (auto &e : g.effects) {
        float age = std::max(0.f, e.age - (1 - alpha) / 120.f), u = sat(age / e.life), fade = 1 - u;
        V p = e.p;
        if (e.kind == FxKind::Spark || e.kind == FxKind::Shard || e.kind == FxKind::Dust ||
            e.kind == FxKind::Flame)
            p = p - e.v * (e.age - age);
        switch (e.kind) {
        case FxKind::Spark: {
            V tail = p - e.v * std::min(age, .012f + e.seed * .015f);
            V c = lerp(V{1, .12f, .018f}, V{1, .76f, .32f}, fade * fade);
            streak(tail, p, e.size * (.4f + .6f * fade), c, 1 + fade * 5);
            break;
        }
        case FxKind::Shard: {
            float spin = e.seed * 7 + age * (4 + e.seed * 13);
            mesh(e.mesh, p, V{1, .53f, 1.35f} * (e.size * sat(fade * 7)), e.color,
                 e.mesh == Mesh::Casting ? Concrete : Steel, 0, rotation(spin, spin * .67f));
            break;
        }
        case FxKind::Mark:
            mesh(Mesh::Casting, p, V{1, .76f, .037f} * (e.size * sat(fade * 5)), e.color, Paint, 0,
                 axes(e.direction));
            break;
        case FxKind::Dust:
        case FxKind::Flame: {
            bool fire = e.kind == FxKind::Flame;
            float size = e.size * (.68f + 2.6f * std::sqrt(u)),
                  opacity = (fire ? .93f : .78f) * sat(age * 62 + .10f) * fade;
            clouds.push_back({{p, size}, {e.color, opacity}, {e.seed, u, fire ? 1.f : 0.f, age}});
            break;
        }
        case FxKind::Flash:
            lights.push_back(
                {{p, 2.1f + e.size * 4.5f}, {e.color, e.size * 99 * fade * fade}, {{0, -1, 0}, -1}});
            particles.emplace_back(p, e.size * (.20f + .60f * u));
            particles.emplace_back(e.color, fade * fade);
            break;
        case FxKind::Tracer: {
            float head = std::min(e.size, .9f + age * 700),
                  tail = std::max(.72f, head - std::min(3.1f, e.size * .42f));
            streak(p + e.v * tail, p + e.v * head, .018f * fade + .006f, e.color, 2.8f * fade);
            break;
        }
        case FxKind::Mote:
            particles.emplace_back(p, e.size * (1 - .45f * u));
            particles.emplace_back(e.color, fade);
            break;
        }
    }
}
} // namespace dc
