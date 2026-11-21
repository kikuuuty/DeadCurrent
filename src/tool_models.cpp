#include "assembly.hpp"
namespace dc {
namespace {
const V basalt{.047f, .057f, .063f}, parker{.114f, .136f, .139f}, steel{.303f, .337f, .329f},
    ochre{.53f, .285f, .077f}, bone{.49f, .455f, .338f}, green{.185f, .24f, .204f}, blueLED{.19f, .85f, .96f};
constexpr Frame leftSide{{0, 0, -1}, {0, 1, 0}, {1, 0, 0}};
void stud(Assembly &a, V p, float d) {
    a.put(Mesh::Tube, p, {d, d, .006f}, steel, Steel, leftSide);
    a.put(Mesh::Bevel, p + V{-.0036f, 0, 0}, {d * .55f, d * .11f, .0016f}, basalt, Paint, leftSide);
}
void keyway(Assembly &a, V p, float l) {
    a.put(Mesh::RifleSpine, p, {.006f, .019f, l}, basalt, Rubber);
    a.put(Mesh::Bevel, p + V{-.0038f, -.003f, l * .043f}, {.003f, .004f, l * .72f}, steel);
}
void heatTube(Assembly &a, V p, float d, float l, V tint) {
    a.put(Mesh::Tube, p, {d, d, l}, tint);
    for (int i = 0; i < 3; i++)
        a.put(Mesh::Ring, p + V{0, 0, l * (.28f + i * .077f)}, {d * 1.16f, d * 1.16f, .007f}, basalt);
}
void sleeve(Assembly &a, V wrist, V elbow, bool left) {
    V dir = elbow - wrist;
    Frame f = axes(dir);
    a.put(Mesh::FieldSleeve, (wrist + elbow) * .5f, {.159f, .158f, len(dir)}, V{.106f, .114f, .088f}, Canvas,
          f);
    a.put(Mesh::Casting, lerp(wrist, elbow, .078f), {.101f, .101f, .067f}, {.092f, .082f, .064f}, Canvas, f);
    a.put(Mesh::Mantlet, lerp(wrist, elbow, .40f) + V{left ? -.036f : .03f, .025f, 0}, {.082f, .046f, .11f},
          green, Canvas, f);
    a.put(Mesh::Ring, lerp(wrist, elbow, .14f), {.116f, .112f, .015f}, parker, Rubber, f);
    a.put(Mesh::RifleSpine, lerp(wrist, elbow, .14f) + V{-.036f, .028f, 0}, {.013f, .025f, .039f}, basalt,
          Rubber, f);
}
void glove(Assembly &a, V hand, bool left, float open, float trigger, V elbow, float wristTurn = 0) {
    Frame original = a.basis;
    V origin = a.origin, elbowWorld = origin + original.apply(elbow);
    V palm = origin + original.apply(hand);
    a.basis = a.orient(rotation(wristTurn, -.34f * wristTurn));
    a.origin = palm - a.basis.apply(hand);
    V delta = elbowWorld - a.origin;
    elbow = {dot(delta, a.basis.r), dot(delta, a.basis.u), dot(delta, a.basis.f)};
    float s = left ? -1.f : 1.f;
    a.put(Mesh::Carapace, hand, {.084f, .095f, .139f}, {.096f, .087f, .064f}, Canvas,
          rotation(s * .13f, -.15f));
    for (int j = 0; j < 4; j++) {
        float z = .056f - .029f * j;
        V kn = hand + V{s * .029f, .016f, z};
        float extend = open * (1 - j * .12f);
        if (!left && !j)
            extend = sat(.38f + open * .55f - .42f * trigger);
        V mid = hand + V{s * (.018f + .013f * extend), -.029f, z + .009f + .029f * extend};
        V tip = hand + V{s * (-.023f + .052f * extend), -.033f - .019f * extend, z + .013f + .047f * extend};
        a.put(Mesh::Greave, kn, {.036f, .040f, .038f}, parker, Rubber, rotation(s * .13f, .16f));
        a.strut(kn, mid, .031f, .031f, basalt, Mesh::Casting, Rubber);
        a.strut(mid, tip, .031f, .027f, {.11f, .107f, .084f}, Mesh::Casting, Canvas);
    }
    a.strut(hand + V{s * .028f, .025f, -.052f}, hand + V{s * .032f, .055f, .015f}, .045f, .039f, parker,
            Mesh::Greave, Canvas);
    a.strut(hand + V{s * .032f, .055f, .015f}, hand + V{s * .018f, .06f, .057f}, .038f, .038f, parker,
            Mesh::Casting, Canvas);
    V wrist = hand + V{s * .009f, -.021f, -.070f};
    sleeve(a, wrist, elbow, left);
    a.origin = origin;
    a.basis = original;
}
float ramp(float t, float a, float b) {
    return eased((t - a) / (b - a));
}
float beat(float t, float a, float b, float c, float d) {
    return ramp(t, a, b) * (1 - ramp(t, c, d));
}
struct Service {
    V tilt{}, shift{}, port{}, grip{}, hand{};
    float reach{}, work{}, cant{}, latch{}, oldTime{}, open{}, wrist{}, knuckle{}, carrier{};
};
// A contact has a fast attack and a small damped return. Sample it in seconds:
// the material response shouldn't slow down just because a reload lasts longer.
float contact(float age, float frequency) {
    if (age < 0)
        return 0;
    float x = frequency * age;
    return std::sin(x) * std::exp(-.59f * x) * 2.1f;
}
Service service(int id, float t, bool empty) {
    Service s;
    const auto &k = reloadBeats[id];
    float seconds = guns[id].reload;
    float windup = beat(t, 0, .045f, .045f, .105f);
    float present = ramp(t, .044f, k.release - .025f) * (1 - ramp(t, k.recover, .975f));
    float flick = contact((t - k.release) * seconds, 36);
    float seat = contact((t - k.seat) * seconds, id == 2 ? 31.f : 48.f);
    float lock = contact((t - k.lock) * seconds, id == 0 ? 54.f : 39.f);
    float drive = ramp(t, k.seat - (id == 2 ? .072f : .049f), k.seat);
    float carryIn = ramp(t, k.gather, k.align);
    float show = ramp(t, k.release, k.gather);
    s.work = beat(t, k.seat + .035f, k.lock - .047f, k.lock + .014f, k.recover + .035f);
    s.latch = beat(t, k.release - .07f, k.release, k.lock - .035f, k.lock);
    s.reach = beat(t, .018f, k.release - .045f, k.recover - .025f, .974f);
    s.oldTime = std::max(0.f, t - k.release) * seconds;
    s.open = beat(t, .018f, .063f, k.release - .05f, k.release) +
             .84f * beat(t, k.seat + .012f, k.seat + .054f, k.lock - .058f, k.lock);
    const V tilts[] = {{-.21f, .19f, .76f}, {-.27f, -.105f, .83f}, {.17f, .14f, -.66f}};
    const V shift[] = {{-.082f, .105f, .100f}, {-.085f, .095f, .097f}, {-.078f, .081f, .085f}};
    const V ports[] = {{0, -.157f, -.077f}, {0, -.119f, .055f}, {0, -.095f, .034f}};
    const V feeds[] = {{-.17f, -.24f, -.032f}, {-.21f, -.29f, -.06f}, {-.29f, -.19f, .08f}};
    const V gap[] = {{-.012f, -.071f, -.012f}, {-.014f, -.095f, .008f}, {-.095f, -.042f, .026f}};
    float rollSign = id == 2 ? -1.f : 1.f;
    s.tilt = tilts[id] * (present - .16f * windup) + V{-.038f, .034f, rollSign * .135f} * flick +
             V{.046f, .080f, -rollSign * .127f} * seat + V{-.033f, -.056f, rollSign * .077f} * lock;
    s.shift = shift[id] * present + V{.010f, -.016f, -.023f} * windup + V{.009f, .023f, .019f} * seat +
              V{0, -.013f, -.023f} * lock;
    s.port = ports[id];
    // Lead with the wrist through an arc, hover just outside the socket, then
    // traverse the final gap in one stroke. The seated part stays fixed; the
    // palm and receiver absorb the impulse on different frames.
    V feed = lerp(feeds[id], gap[id], carryIn) + V{-.044f, .013f, -.045f} * std::sin(pi * carryIn);
    s.grip = s.port + feed * (1 - drive) + V{-.17f, -.55f, 0} * (1 - show);
    s.cant = (id == 2 ? -.91f : .62f) * (1 - carryIn) + .10f * (carryIn - drive);
    s.hand = lerp(s.port, s.grip, show) + V{-.046f, -.032f, 0};
    s.hand.y += .018f * contact((t - k.seat) * seconds - .012f, 44);
    s.wrist = -.55f * s.reach + s.cant * show * .48f;
    s.knuckle = beat(t, k.seat - .04f, k.seat, k.seat + .03f, k.seat + .095f);
    V finish;
    if (id == 0) {
        // A quick thumb-side sweep; the lit bridge snaps home at the catch.
        finish = {-.040f, .041f, -.078f};
        s.tilt.y += .086f * s.work;
        s.wrist += .99f * s.work;
    } else if (id == 1) {
        // Two distinct accents: the palm seats the box, then the off hand
        // gathers back and knocks the receiver before returning to the fore-end.
        finish = empty ? V{-.069f, .017f, -.110f} : V{-.049f, -.012f, .088f};
        s.carrier = beat(t, k.seat + .065f, k.lock - .052f, k.lock - .030f, k.lock);
        finish.z -= empty ? .049f * s.carrier : 0;
        s.hand.x -= .055f * beat(t, k.seat + .025f, k.seat + .085f, k.lock - .07f, k.lock);
        s.wrist += .72f * s.work;
    } else {
        // Hold the heavy tray against its stop, then drive the sled forward.
        finish = {-.067f, -.043f, .15f - .076f * s.latch};
        s.shift.z -= .038f * s.work;
        s.tilt.z -= .096f * s.work;
        s.wrist += .95f * s.work;
    }
    s.hand = lerp(s.hand, finish, s.work);
    return s;
}
void magazine(Assembly &parent, int id, V center, float roll, float pitch, uint64_t key) {
    Frame local = rotation(0, pitch);
    V r = local.r;
    local.r = r * std::cos(roll) + local.u * std::sin(roll);
    local.u = local.u * std::cos(roll) - r * std::sin(roll);
    Assembly m{parent.out, parent.origin + parent.basis.apply(center), parent.orient(local), 1, key, true};
    const V sizes[] = {{.060f, .081f, .084f}, {.067f, .18f, .105f}, {.098f, .115f, .108f}};
    auto size = sizes[id];
    m.put(Mesh::MagShoe, {}, size, id == 2 ? basalt : parker);
    for (int s : {-1, 1})
        for (int j = 0; j < 3; ++j)
            m.put(Mesh::Greave, {s * size.x * .5f, 0, (j - 1) * size.z * .23f}, {.007f, size.y * .65f, .012f},
                  basalt);
    m.put(Mesh::Bevel, {0, size.y * .46f, 0}, {size.x * .90f, .012f, size.z * .80f},
          id == 0   ? blueLED
          : id == 1 ? ochre
                    : steel,
          id == 0 ? Lamp : Steel, {}, id == 0 ? .8f : 0);
}
} // namespace
void toolModel(Visuals &v, const Game &g, float alpha) {
    const auto &carry = g.carry;
    int id = g.swap > .17f ? carry.holstered : g.gun;
    float stow = g.swap > .17f ? eased((.32f - g.swap) / .15f) : eased(g.swap / .17f);
    bool servicing = g.reload > 0;
    float remaining =
        servicing && carry.previousReload >= g.reload ? mix(carry.previousReload, g.reload, alpha) : g.reload;
    float t = servicing ? sat(1 - remaining / guns[id].reload) : 0;
    Service svc = service(id, t, g.mag[id] == 0);
    float age = carry.firedGun == id ? carry.shotAge : 10.f;
    if (carry.firedGun == id && carry.previousShotAge <= age)
        age = mix(carry.previousShotAge, age, alpha);
    float cycle = beat(age, -.006f, .019f, .025f, id == 1 ? .082f : .128f);
    V blow = lerp(carry.previousBlow, carry.blow, alpha) * mix(1.f, .44f, g.aim);
    V angles = lerp(carry.previous.angles, carry.pose.angles, alpha);
    V offset = lerp(carry.previous.offset, carry.pose.offset, alpha);
    Frame a = rotation(g.yaw - .18f * (1 - g.aim) + svc.tilt.x + angles.x + .23f * stow + .28f * blow.z,
                       g.pitch + g.kick + .041f * (1 - g.aim) + svc.tilt.y - stow * .71f + angles.y + blow.x);
    float roll = svc.tilt.z - .046f * (1 - g.aim) + angles.z + .19f * stow + blow.z;
    V r = a.r;
    a.r = r * std::cos(roll) + a.u * std::sin(roll);
    a.u = a.u * std::cos(roll) - r * std::sin(roll);
    float sight = id == 0 ? .070f : id == 1 ? .103f : .09f;
    V p = v.camera.p + v.camera.a.apply(offset + svc.shift +
                                        V{mix(id == 0 ? .202f : .222f, 0, g.aim),
                                          mix(-.204f, -sight, g.aim) - .32f * stow + .11f * blow.x,
                                          mix(id == 0 ? .50f : .62f, .48f, g.aim) - blow.y - .086f * stow});
    Assembly m{v, p, a, 1, uint64_t(1 + id) << 16, true};
    if (id == 0 && !g.mag[0])
        cycle = std::max(cycle, 1 - ramp(t, reloadBeats[0].lock - .026f, reloadBeats[0].lock));
    V muzzle{}, left{}, right{};
    if (id == 0) {
        // ARC / 9: short split-backed slide and hooked palm swell. Sight posts
        // ride on the slide; the dark saddle is visible in its recessed top.
        m.put(Mesh::RifleSpine, {0, -.023f, .015f}, {.069f, .085f, .256f}, basalt);
        m.put(Mesh::ArcShroud, {0, .016f, .024f - .024f * cycle}, {.082f, .089f, .31f}, V{.30f, .32f, .306f},
              Enamel);
        m.put(Mesh::GripSkin, {0, -.103f, -.07f}, {.068f, .169f, .117f}, green, Canvas);
        m.put(Mesh::StockWeb, {0, -.084f, .014f}, {.026f, .085f, .13f}, basalt);
        m.put(Mesh::Brake, {0, .015f, .18f}, {.062f, .062f, .060f}, parker);
        keyway(m, {-.041f, .025f, -.015f - .024f * cycle}, .088f);
        for (int j = 0; j < 5; j++) {
            m.put(Mesh::Bevel, {-.040f, .018f, -.103f + j * .010f - .024f * cycle}, {.005f, .029f, .004f},
                  basalt, Paint, rotation(0, -.25f));
        }
        for (int k : {-1, 1})
            m.put(Mesh::Greave, {k * .023f, .062f, -.096f - .024f * cycle}, {.011f, .027f, .030f}, parker);
        m.put(Mesh::Greave, {0, .047f, .139f}, {.020f, .047f, .025f}, basalt);
        m.put(Mesh::Bevel, {0, .068f, .136f}, {.007f, .008f, .014f}, blueLED, Lamp, {}, 1.15f);
        m.put(Mesh::RifleSpine, {-.038f, -.012f, -.063f}, {.008f, .015f, .049f}, ochre, Enamel);
        for (int j = 0; j < 4; j++)
            m.put(Mesh::Bevel, {0, .052f, -.088f + j * .016f - .024f * cycle}, {.045f, .006f, .006f}, parker);
        m.label({-.042f, .004f, .110f}, "A-09", .014f, bone, leftSide);
        muzzle = {0, .016f, .215f};
        right = {.032f, -.097f, -.074f};
    } else if (id == 1) {
        // MK / 41: ochre upper bridge, slotted motor jacket and folding open stock.
        m.put(Mesh::StockWeb, {0, -.031f, -.233f}, {.076f, .122f, .212f}, basalt, Enamel);
        m.put(Mesh::GripSkin, {0, -.101f, -.088f}, {.072f, .143f, .108f}, basalt, Rubber);
        m.put(Mesh::StockWeb, {0, -.075f, -.018f}, {.023f, .071f, .118f}, parker);
        m.put(Mesh::RifleSpine, {0, -.006f, -.019f}, {.094f, .134f, .331f}, V{.262f, .245f, .173f}, Enamel);
        m.put(Mesh::ArcShroud, {0, .037f, -.048f - .016f * cycle}, {.081f, .061f, .239f}, parker);
        m.put(Mesh::RifleSpine, {-.046f, .019f, -.089f}, {.009f, .046f, .13f}, green, Enamel);
        m.put(Mesh::HeatCage, {0, .014f, .179f}, {.101f, .102f, .25f}, green, Enamel);
        heatTube(m, {0, .015f, .224f}, .042f, .31f, parker);
        m.put(Mesh::Brake, {0, .015f, .391f}, {.072f, .072f, .094f}, basalt);
        keyway(m, {-.0485f, .011f, -.063f}, .139f);
        m.put(Mesh::Talon, {-.058f, .008f, -.105f - cycle * .041f - (g.mag[1] == 0 ? .049f * svc.carrier : 0)},
              {.032f, .024f, .047f}, steel);
        m.put(Mesh::RifleSpine, {-.049f, -.019f, .074f}, {.006f, .038f, .103f}, ochre, Enamel);
        m.put(Mesh::ArcShroud, {0, .039f, -.181f}, {.088f, .069f, .096f}, green, Enamel);
        m.put(Mesh::Bellows, {0, -.020f, -.183f}, {.073f, .075f, .066f}, basalt, Rubber);
        m.label({-.0535f, -.017f, .114f}, "MK-41", .020f, basalt, leftSide);
        for (float z : {-.149f, -.024f, .117f})
            stud(m, {-.047f, -.025f, z}, .012f);
        m.put(Mesh::StockWeb, {0, .069f, -.076f}, {.065f, .043f, .097f}, basalt);
        m.put(Mesh::SightWindow, {0, .104f, -.074f}, {.078f, .078f, .069f}, parker, Enamel);
        m.put(Mesh::SightWindow, {0, .104f, -.110f}, {.076f, .076f, .008f}, basalt);
        for (int k : {-1, 1}) {
            m.put(Mesh::Bevel, {k * .026f, .060f, -.074f}, {.009f, .014f, .087f}, steel);
            m.put(Mesh::Tube, {k * .033f, .079f, -.108f}, {.008f, .008f, .006f}, steel);
        }
        m.label({-.049f, .012f, .013f}, "YARD DIV.", .012f, bone, leftSide);
        m.put(Mesh::Brake, {.045f, .086f, -.069f}, {.025f, .025f, .028f}, parker, Steel, axes({1, 0, 0}));
        for (int j = 0; j < 5; j++)
            m.put(Mesh::Bevel, {0, .061f, .083f + j * .029f}, {.054f, .008f, .012f}, basalt);
        for (int j = 0; j < 3; j++)
            m.put(Mesh::Bevel, {-.051f, .026f, .113f + j * .024f}, {.003f, .011f, .009f}, ochre, Enamel,
                  rotation(0, -.43f));
        m.put(Mesh::Greave, {0, .066f, .287f}, {.024f, .067f, .033f}, basalt);
        m.put(Mesh::Bevel, {0, .102f, .286f}, {.007f, .013f, .015f}, blueLED, Lamp, {}, 1.15f);
        muzzle = {0, .016f, .445f};
        right = {.034f, -.09f, -.092f};
        left = {-.052f, -.054f, .175f};
    } else {
        // BREACH / 8: low broad breech, short twin thermal sleeves, heavy ribbed sled.
        m.put(Mesh::StockWeb, {0, -.048f, -.265f}, {.092f, .144f, .22f}, green, Enamel);
        m.put(Mesh::ScatterSpine, {0, .002f, -.05f}, {.133f, .144f, .345f}, V{.31f, .157f, .069f}, Enamel);
        m.put(Mesh::ArcShroud, {0, .046f, -.048f}, {.098f, .061f, .223f}, parker);
        m.put(Mesh::GripSkin, {0, -.103f, -.115f}, {.087f, .149f, .105f}, basalt, Rubber);
        m.put(Mesh::StockWeb, {0, -.08f, -.034f}, {.035f, .083f, .138f}, basalt);
        for (int s : {-1, 1}) {
            heatTube(m, {s * .032f, .019f, .222f}, .054f, .355f, parker);
            m.put(Mesh::Brake, {s * .032f, .019f, .405f}, {.067f, .067f, .081f}, parker);
        }
        float slide = .102f * beat(age, .105f, .235f, .295f, .425f) + .076f * svc.latch;
        m.put(Mesh::HeatCage, {0, -.034f, .165f - slide}, {.143f, .111f, .243f}, V{.22f, .15f, .096f}, Enamel);
        m.put(Mesh::Bellows, {0, -.030f, .169f - slide}, {.083f, .094f, .25f}, basalt, Rubber);
        m.put(Mesh::SightWindow, {0, .088f, -.184f}, {.065f, .052f, .025f}, parker, Steel);
        m.put(Mesh::Greave, {0, .060f, .345f}, {.022f, .06f, .035f}, parker);
        m.put(Mesh::Bevel, {0, .089f, .345f}, {.010f, .010f, .020f}, ochre, Lamp, {}, .9f);
        for (int j = 0; j < 3; j++)
            m.put(Mesh::RifleSpine, {0, .077f, -.145f + j * .061f}, {.062f, .011f, .043f}, basalt);
        m.put(Mesh::Bellows, {-.038f, .025f, .140f}, {.058f, .058f, .115f}, parker);
        keyway(m, {-.066f, .014f, -.089f}, .134f);
        m.label({-.068f, -.014f, .017f}, "BREACH", .017f, bone, leftSide);
        muzzle = {0, .019f, .454f};
        right = {.039f, -.094f, -.11f};
        left = {-.064f, -.059f, .165f - slide};
    }
    // Keep elbows near their camera-space shoulder anchors while the wrists
    // follow the receiver. The forearms no longer rotate like stocks welded on.
    auto elbow = [&](V anchor) {
        V d = v.camera.p + v.camera.a.apply(anchor) - p;
        return V{dot(a.r, d), dot(a.u, d), dot(a.f, d)};
    };
    glove(m, right, false, svc.reach, beat(age, -.015f, .008f, .045f, .11f), elbow({.34f, -.43f, .09f}));
    if (!id)
        left = {-.042f, -.128f, -.039f};
    glove(m, lerp(left, svc.hand, svc.reach) + V{-.04f * std::sin(pi * svc.reach), 0, 0}, true, sat(svc.open),
          0, elbow({-.29f - .027f * svc.knuckle, -.40f + .022f * svc.knuckle, .14f}), svc.wrist);
    uint64_t magKey = uint64_t(40 + 2 * id + (carry.reloadCount[id] & 1)) << 16;
    if (!servicing || t >= reloadBeats[id].release)
        magazine(m, id, servicing ? svc.grip : svc.port, servicing ? svc.cant : 0, 0, magKey);
    if (servicing && svc.oldTime < .44f) {
        float d = svc.oldTime;
        float swing = id == 0 ? -.55f : id == 1 ? -.31f : -.76f;
        magazine(m, id, svc.port + V{swing * d, -.82f * d - 3.7f * d * d, -.24f * d}, swing * 7 * d, 3.2f * d,
                 magKey ^ (1ull << 16));
    }
    if(g.flash>0&&carry.firedGun==id)
        v.muzzleFlash(p+a.apply(muzzle),a,id,g.flash/.065f,float(carry.shotNumber%97));
}
} // namespace dc
