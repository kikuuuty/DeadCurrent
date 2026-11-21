#include "world.hpp"
#include <queue>
namespace dc {
World::World() {
    const V cement{.29f, .30f, .28f}, metal{.20f, .25f, .25f}, dark{.075f, .095f, .10f},
        gold{.46f, .25f, .060f}, ice{.33f, .64f, .66f}, hot{1, .35f, .088f};
    auto box = [&](V p, V s, V c, int mat = Steel, bool solid = false, float glow = 0) {
        scenery.push_back(part(Mesh::Box, p, s, c, mat, glow));
        if (solid)
            solids.push_back({p - s * .5f, p + s * .5f,mat});
        else if(s.y>1 && ((s.x<.65f&&s.z>1)||(s.z<.65f&&s.x>1)))
            wallSkins.push_back({p-s*.5f,p+s*.5f,mat});
    };
    auto tube = [&](V a, V b, float r, V c, int mat = Steel) {
        auto ax = axes(b - a);
        scenery.push_back(part(Mesh::Tube, (a + b) * .5f, {r * 2, r * 2, len(b - a)}, c, mat, 0, ax));
    };
    auto light = [&](V p, V c, float rad, float power, V d = {0, -1, 0}, float cone = -1) {
        lights.push_back({{p, rad}, {c, power}, {unit(d), cone}});
    };
    auto label = [&](V p, const char *text, float h, float yaw, V color) {
        Frame a = rotation(yaw);
        for (int k = 0; text[k]; ++k)
            if (text[k] != ' ')
                scenery.push_back(part(Mesh::Box, p + a.r * (k * h * .58f), {h * .75f, h, .015f}, color, Letter,
                                       .10f, a, (float)text[k]));
    };
    box({0, -.65f, 0}, {44, 1.3f, 52}, cement, Concrete, true);
    for (int s : {-1, 1}) {
        box({s * 22.f, 5, 0}, {1, 10, 53}, cement, Concrete, true);
        box({0, 5, s * 26.f}, {44, 10, 1}, cement, Concrete, true);
        // Raised service galleries with a flight of stairs at either end.
        box({s * 16.5f, 1.55f, 0}, {9, 3.1f, 17}, metal, Paint, true);
        for (int z : {-1, 1})
            for (int j = 0; j < 14; j++) {
                float h = 3.1f * (14 - j) / 14;
                box({s * 16.5f, h / 2, z * (8.8f + j * .6f)}, {9, h, .602f}, metal, Grate, true);
                box({s * 16.5f, h + .01f, z * (9.04f + j * .6f)}, {8.94f, .02f, .085f}, gold, Paint);
            }
        for (int z : {-6, 0, 6}) {
            box({s * 12.25f, 3.67f, (float)z}, {.16f, 1.14f, .16f}, gold);
            tube({s * 12.25f, 4.2f, z - 2.91f}, {s * 12.25f, 4.2f, z + 2.91f}, .075f, gold);
        }
        for (int j = -3; j <= 3; j++) {
            float z = j * 7.f;
            box({s * 21.25f, 4.9f, z}, {.54f, 8.9f, 6.72f}, j % 2 ? metal : dark, Paint);
            box({s * 20.9f, 5.8f, z - 3.38f}, {1.08f, 11.6f, .52f}, metal, Steel, true);
            for (int k = 0; k < 5; k++)
                box({s * 20.91f, 5.8f + .26f * k, z}, {.18f, .11f, 4.75f}, dark, Grate);
            box({s * 20.75f, 4.9f, z}, {.22f, .12f, j % 2 ? .66f:1.22f}, s<0 ? ice : hot, Lamp, false, 2.8f);
            if (j % 2 == 0)
                light({s * 19.6f, 5.2f, z}, s < 0 ? ice : hot, 13, 22, {-s * .65f, -1, 0}, .43f);
            for (int k = 0; k < 2; k++)
                tube({s * (20.65f - .55f * k), 8.8f, z - 3.52f}, {s * (20.65f - .55f * k), 8.8f, z + 3.52f},
                     .22f, k ? gold : metal);
        }
        for (int j = -2; j <= 2; j++) {
            float x = j * 8.f;
            box({x, 4.6f, s * 25.34f}, {7.87f, 9.1f, .31f}, metal, Paint);
            for (int k = 0; k < 4; k++)
                box({x, 1.35f + k * 1.7f, s * 25.1f}, {7.66f, .055f, .32f}, dark);
            box({x - 3.9f, 5.4f, s * 24.98f}, {.6f, 10.8f, .85f}, cement, Concrete, true);
            if(j%2) box({x, 8.8f, s * 24.95f}, {1.8f, .13f, .2f}, hot, Lamp, false, 3);
        }
        box({0, 2.6f, s * 25.03f}, {7.3f, 5.2f, .45f}, dark, Grate, true);
        for (int a : {-1, 1})
            box({a * 3.75f, 2.6f, s * 24.79f}, {.25f, 5.2f, .48f}, gold, Warning);
        label({s * -3.9f, 6.35f, s * 24.95f}, s > 0 ? "RELAY 09" : "LOCK 02", 1.65f, s > 0 ? 0.f : pi,
              {.83f, .83f, .68f});
        light({0, 6.5f, s * 22.f}, ice, 15, 26);
        for (int j = -2; j <= 2; j++)
            if (j != 0) {
                float z = j * 9.f;
                box({s * 8.8f, .018f, z}, {.16f, .032f, 8.7f}, gold, Paint);
            }
    }
    // Overhead gantries, suspended luminaires and open skylight strips.
    for (int j = -2; j <= 2; j++) {
        float z = j * 10.f;
        for (int s : {-1, 1}) {
            float reach=s<0?10.f:6.8f;
            scenery.push_back(part(Mesh::RibRoof,{s*(21.8f-reach*.5f),12.04f,z},{reach,1.06f,9.92f},
                                   s<0?metal:dark,Paint,0,rotation(s>0?pi:0)));
        }
        if(j==-1) box({0, 10.7f, z}, {43, .31f, .55f}, metal);
        for (int k = -5; k <= 5; k++) {
            if(j!=-1&&std::abs(k)<4)continue;
            float x = k * 3.8f;
            tube({x - 1.9f, 10.7f, z}, {x, 11.83f, z}, .09f, metal);
            tube({x, 11.83f, z}, {x + 1.9f, 10.7f, z}, .09f, metal);
        }
        for (int s : {-1, 1}) {
            box({s * 17.f, 11.34f, z}, {1.8f, .35f, .67f}, dark);
            box({s * 17.f, 11.12f, z}, {1.44f, .075f, .45f}, {.98f, .62f, .35f}, Lamp, false, 4);
            light({s * 17.f, 10.9f, z}, {1, .64f, .37f}, 17, 31, {0, -1, 0}, .50f);
        }
    }
    auto crate = [&](V p, float w, float h) {
        solids.push_back({p+V{-w*.5f,0,-1.2f},p+V{w*.5f,h,1.2f}});
        if(std::abs(p.z)>15){
            float unit=h*.89f/1.179f;box(p+V{0,h*.055f,0},{w,h*.11f,2.35f},dark);
            scenery.push_back(part(Mesh::Compressor,p+V{0,h*.555f,0},V{.598f,1.179f,1.676f}*unit,{1,1,1},CompressorFinish,0,rotation(p.x>0?pi*.5f:pi*1.5f)));
            // Keep the service trolleys inside the original shipping skid.
            for(int s:{-1,1}){
                scenery.push_back(part(Mesh::StockWeb,p+V{s*(w*.5f-.13f),.64f,0},{.14f,.75f,2.34f},metal,Steel));
                tube(p+V{s*w*.44f,.32f,-.85f},p+V{s*w*.44f,.96f,-.85f},.055f,gold);}
            return;}
        scenery.push_back(part(Mesh::FlightCase,p+V{0,h*.5f,0},{w,h,2.40f},metal,Paint));
        for (int k : {-1, 1}) {
            scenery.push_back(part(Mesh::StockWeb,p+V{k*(w*.5f-.12f),h*.52f,0},{.19f,h*.96f,2.37f},dark,Steel));
            box(p + V{0, h * .77f, k * 1.185f}, {w*.52f, .115f, .065f}, gold, Warning);
            scenery.push_back(part(Mesh::FlightCase,p+V{k*w*.20f,h*.92f,0},{w*.34f,h*.18f,1.92f},dark,Grate));
        }
        for(int k:{-1,1})box(p+V{k*w*.36f,.09f,0},{.23f,.18f,2.4f},dark);
    };
    for (int s : {-1, 1}) {
        crate({s * 6.f, 0, s * 7.f}, 3.5f, 1.85f);
        crate({s * 5.f, 0, -s * 16.f}, 3.1f, 1.26f);
        crate({s * 17.4f, 3.1f, s * 3.f}, 2.6f, 1.55f);
    }
    // Paired heat exchangers frame the open central lane.
    for (int s : {-1, 1}) {
        V p{s * 5.3f, 0, 0};
        if(s<0){solids.push_back({p+V{-1.20f,0,-1.70f},p+V{1.20f,2.9f,1.70f}});continue;}
        solids.push_back({p+V{-1.2f,0,-1.7f},p+V{1.2f,2.9f,1.7f}});
        box(p+V{0,.21f,0},{2.4f,.42f,3.4f},dark,Steel);
        for (int j : {-1, 1}) {
            V q = p + V{0, 0, j * .84f};
            tube(q + V{0, .22f, 0}, q + V{0, 3.5f, 0}, 1.13f, metal);
            for (int k = 0; k < 7; k++)
                tube(q + V{0, .40f + k * .46f, 0}, q + V{0, .50f + k * .46f, 0}, 1.17f, k == 5 ? gold : dark);
        }
        for(int edge:{-1,1})box(p+V{edge*1.02f,3.35f,0},{.15f,.19f,3.48f},metal);
        box(p + V{0, 2.75f, -1.74f}, {1.65f, .11f, .12f}, hot, Lamp, false, 5);
        light(p + V{0, 2.9f, -2.1f}, hot, 6, 8);
    }
    for (int k = -5; k <= 5; k++) {
        box({k * 3.5f, .012f, 0}, {.025f, .015f, 50}, dark);
        for (int s : {-1, 1})
            box({k * 3.5f, .016f, s * 10.8f}, {1.9f, .02f, .13f}, gold, Paint);
    }
    for (int k = -6; k <= 6; k++)
        box({0, .012f, k * 4.f}, {42, .015f, .035f}, dark);
    // Maintenance hardware: louvered vaults, load-bearing ribs, wired junction boxes,
    // numbered bulkheads and glazed observation ports. All coordinates are in metres.
    for (int s : {-1, 1}) {
        // Distant pressure stacks and roofline beyond the playable perimeter.
        for (int k = -2; k <= 2; k++) {
            float x = k * 13.f + s * 2.f, z = s * (38.f + std::abs(k) * 3.f), h = 14.f + ((k + 3) * 7 % 9);
            box({x, 5.6f, z}, {10, 11.2f, 8}, {.17f, .19f, .19f}, Concrete);
            tube({x, 9, z}, {x, h, z}, 1.35f, dark);
            for (int b = 0; b < 4; b++)
                tube({x, h - .25f - b * .8f, z}, {x, h - b * .8f, z}, 1.45f, metal);
            box({x, h + .10f, z}, {.22f, .20f, .22f}, hot, Lamp, false, 2.7f);
        }
        for (int j = -2; j <= 2; j++) {
            float x = j * 8.f, z = s * 24.86f;
            if (j) {
                box({x, 5.7f, z}, {6.65f, 3.4f, .42f}, dark, Steel);
                for (int n = 0; n < 9; n++)
                    box({x - 2.84f + n * .71f, 5.65f, z - s * .27f}, {.51f, 2.93f, .25f}, metal, Grate);
                box({x, 3.57f, z - s * .28f}, {6.85f, .35f, .25f}, gold, Warning);
                for (int k : {-1, 1}) {
                    box({x + k * 3.45f, 4.1f, z}, {.36f, 8.2f, 1.1f}, dark, Steel);
                    tube({x + k * 3.38f, 1, z - s * .58f}, {x + k * 3.38f, 7.68f, z - s * .58f}, .12f, metal);
                }
            } else {
                for (int k : {-1, 1}) {
                    box({k * 1.81f, 2.56f, s * 24.68f}, {3.40f, 4.85f, .31f}, {.15f, .185f, .19f}, Paint);
                    for (int h = 0; h < 6; h++)
                        box({k * 1.81f, .61f + h * .74f, s * 24.49f}, {3.04f, .069f, .13f}, dark);
                    box({k * 2.80f, 2.7f, s * 24.42f}, {.11f, 3.55f, .09f}, hot, Lamp, false, 2.8f);
                }
                box({0, 5.22f, s * 24.52f}, {7.82f, .58f, .69f}, dark);
                box({0, 5.23f, s * 24.14f}, {6.86f, .105f, .12f}, gold, Warning);
            }
        }
        for (int j = -1; j <= 1; j++) {
            float z = j * 5.35f;
            // Inset wall terminals, removable access panels and exposed coolant headers.
            box({s * 11.95f, 1.43f, z}, {.23f, 2.82f, 4.88f}, {.155f, .192f, .19f}, Paint);
            for (int h = 0; h < 5; h++)
                box({s * 11.80f, .75f + h * .21f, z}, {.10f, .105f, 3.58f}, dark, Steel);
            box({s * 11.77f, 2.48f, z}, {.10f, .125f, 3.62f}, gold, Warning);
            for (int h : {-1, 1})
                box({s * 11.79f, 1.45f, z + h * 2.05f}, {.20f, 2.75f, .20f}, metal);
            if (j != 0)
                glass.push_back(
                    part(Mesh::Box, {s * 12.26f, 3.70f, z}, {.045f, .78f, 3.9f}, {.13f, .47f, .50f}, Glass));
        }
        for (int z : {-17, 17}) {
            V p{s * 9.7f, 0, (float)z};
            box(p + V{0, .83f, 0}, {.91f, 1.66f, 1.16f}, dark, Paint, true);
            for (int k = 0; k < 6; k++)
                box(p + V{0, .39f + k * .18f, -.60f}, {.71f, .052f, .052f}, metal);
            box(p + V{0, 1.38f, -.62f}, {.60f, .19f, .075f}, dark);
            box(p + V{0, 1.39f, -.68f}, {.42f, .045f, .04f}, ice, Lamp, false, 2);
        }
        // Twin trench drains with raised grate slots; flush enough for strafing.
        for (int j = -5; j <= 5; j++) {
            float z = j * 4.f;
            box({s * 3.45f, .023f, z}, {.52f, .035f, 3.90f}, dark, Grate);
            for (int k = 0; k < 12; k++)
                box({s * 3.45f, .046f, z - 1.78f + k * .32f}, {.45f, .026f, .084f}, metal);
        }
        for (int j = -2; j <= 2; j++) {
            float z = j * 10.f;
            for (int k : {-1, 1}) {
                float x = s * (17.9f + k * .27f);
                tube({x, 11.29f, z - 4.9f}, {x, 11.29f, z + 4.9f}, .115f, k < 0 ? dark : metal);
            }
            box({s * 17.72f, 10.75f, z}, {.38f, 1.56f, .38f}, metal);
        }
    }
    dressPumpHall();
    starts = {{-15, 3.12f, 6}, {15, 3.12f, 6}, {0, 0, 22},   {-8, 0, 18},
              {8, 0, 18},      {-17, 0, -19},  {17, 0, -20}, {0, 0, -22}};
    supplies = {{-15, 3.1f, 0}, {15, 3.1f, 0}, {0, 0, 14}, {-9, 0, -11}, {9, 0, -10}};
    for (auto p : supplies) {
        box(p + V{0, .05f, 0}, {1.75f, .10f, 1.75f}, dark, Grate);
        for (int s : {-1, 1})
            box(p + V{s * .8f, .108f, 0}, {.075f, .035f, 1.55f}, ice, Lamp, false, 3);
    }
    for (int z = 0; z < nz; z++)
        for (int x = 0; x < nx; x++) {
            float px = (float)(x - nx / 2), pz = (float)(z - nz / 2), h = 0;
            for (auto b : solids)
                if (px > b.lo.x - .43f && px < b.hi.x + .43f && pz > b.lo.z - .43f && pz < b.hi.z + .43f)
                    h = std::max(h, b.hi.y);
            bool gallery = std::abs(px) >= 12 && std::abs(px) <= 21 && std::abs(pz) < 18;
            nav[z * nx + x] = (h < .1f || (gallery && h <= 3.11f)) ? h : -99.f;
        }
    for (int z = 3; z < nz - 3; z += 3)
        for (int x = 3; x < nx - 3; x += 3) {
            int n = z * nx + x;
            if (nav[n] >= 0)
                cover.push_back(point(n));
        }
    // Conservative bounds of opaque render geometry crossing the playable eye band.
    // Treat a perforated housing as opaque rather than allowing bots to see through it.
    for(const Part& p:scenery){auto abs3=[](V a){return V{std::abs(a.x),std::abs(a.y),std::abs(a.z)};};
        V c=p.i.p.xyz(),r=(abs3(p.i.x.xyz())+abs3(p.i.y.xyz())+abs3(p.i.z.xyz()))*.5f;
        if(c.y+r.y>.1f&&c.y-r.y<10&&p.i.params.x!=Glass&&p.i.params.x!=Letter)
            visionBlocks.push_back({c-r,c+r});}
}
bool World::visualLine(V a,V b)const{
    if(!sight(a,b))return false;float d=len(b-a);V dir=unit(b-a);
    for(const Solid& box:visionBlocks)if(rayBox(a,dir,box.lo,box.hi,d)<d-.01f)return false;return true;
}
float World::ray(V p, V d, float n, SurfaceHit *hit) const {
    const Solid *nearest=nullptr;
    for (const auto &b : solids) {
        float t=rayBox(p,d,b.lo,b.hi,n);
        if(t<n){n=t;nearest=&b;}
    }
    if(hit&&nearest){
        V a=p+d*n-nearest->lo,b=nearest->hi-(p+d*n);
        float faces[]={a.x,b.x,a.y,b.y,a.z,b.z};
        constexpr V normals[]={{-1,0,0},{1,0,0},{0,-1,0},{0,1,0},{0,0,-1},{0,0,1}};
        int side=int(std::min_element(faces,faces+6)-faces);
        *hit={normals[side],nearest->material};
    }
    return n;
}
// Vertical capsule segment vs a box: closest points in XZ and on both Y intervals.
static bool overlaps(V p, float r, float h, const Solid &b) {
    float dx = p.x - clamp(p.x, b.lo.x, b.hi.x), dz = p.z - clamp(p.z, b.lo.z, b.hi.z);
    float dy = std::max({b.lo.y - (p.y + h - r), p.y + r - b.hi.y, 0.f});
    return dx * dx + dy * dy + dz * dz < r * r - .00001f;
}
void World::move(Body &b, float dt) const {
    int steps = std::max(1, (int)std::ceil(len(b.v) * dt / .16f));
    float h = dt / steps;
    auto blocked = [&](V p) {
        for (auto &s : solids)
            if (overlaps(p, b.radius, b.height, s))
                return true;
        return false;
    };
    for (int k = 0; k < steps; k++) {
        for (int axis : {0, 2}) {
            V q = b.p;
            float &v = axis == 0 ? b.v.x : b.v.z;
            (axis == 0 ? q.x : q.z) += v * h;
            if (!blocked(q))
                b.p = q;
            else if (b.ground && !blocked(q + V{0, .30f, 0})) {
                q.y += .30f;
                b.p = q;
            } else
                v = 0;
        }
        float fall = b.v.y * h;
        V q = b.p + V{0, fall, 0};
        if (blocked(q)) {
            float a = 0, c = 1;
            for (int i = 0; i < 9; i++) {
                float m = (a + c) * .5f;
                if (blocked(b.p + V{0, fall * m, 0}))
                    c = m;
                else
                    a = m;
            }
            b.p.y += fall * a;
            b.ground = fall <= 0;
            b.v.y = 0;
        } else {
            b.p = q;
            b.ground = false;
        }
        if (b.v.y <= 0) {
            float snap = .055f;
            for (auto &s : solids) {
                if (b.p.x >= s.lo.x && b.p.x <= s.hi.x && b.p.z >= s.lo.z && b.p.z <= s.hi.z &&
                    s.hi.y <= b.p.y + .001f && s.hi.y >= b.p.y - snap) {
                    b.p.y = s.hi.y;
                    b.ground = true;
                    b.v.y = 0;
                    break;
                }
            }
        }
    }
}
V World::point(int n) const {
    return {(float)(n % nx - nx / 2), nav[n], (float)(n / nx - nz / 2)};
}
int World::node(V p) const {
    int x = clamp((int)std::round(p.x) + nx / 2, 0, nx - 1),
        z = clamp((int)std::round(p.z) + nz / 2, 0, nz - 1);
    int n = z * nx + x;
    if (nav[n] >= 0)
        return n;
    float best = 1e9f;
    for (int i = 0; i < nx * nz; i++)
        if (nav[i] >= 0) {
            float c = len(point(i) - p);
            if (c < best) {
                best = c;
                n = i;
            }
        }
    return n;
}
std::vector<V> World::path(V a, V b) const {
    return path(a,b,nullptr);
}
std::vector<V> World::path(V a, V b,const std::array<float,nx*nz>* risk) const {
    int s = node(a), t = node(b);
    std::array<float, nx * nz> g;
    g.fill(1e10f);
    std::array<int, nx * nz> parent;
    parent.fill(-1);
    using Q = std::pair<float, int>;
    std::priority_queue<Q, std::vector<Q>, std::greater<Q>> q;
    g[s] = 0;
    q.push({0.f, s});
    int best = s;
    while (!q.empty()) {
        int n = q.top().second;
        q.pop();
        if (len(point(n) - point(t)) < len(point(best) - point(t)))
            best = n;
        if (n == t)
            break;
        for (int d : {-1, 1, -nx, nx}) {
            int v = n + d;
            if (v < 0 || v >= nx * nz || std::abs(v % nx - n % nx) > 1 || nav[v] < 0 ||
                std::abs(nav[v] - nav[n]) > .53f)
                continue;
            float f = g[n] + 1 + std::abs(nav[v] - nav[n])+(risk?(*risk)[v]:0);
            if (f < g[v]) {
                g[v] = f;
                parent[v] = n;
                q.push({f + len(point(v) - point(t)), v});
            }
        }
    }
    std::vector<V> out;
    for (int n = best; n != s && n >= 0; n = parent[n])
        out.push_back(point(n));
    std::reverse(out.begin(), out.end());
    return out;
}
} // namespace dc
