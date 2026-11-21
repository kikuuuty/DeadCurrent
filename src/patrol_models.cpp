#include "assembly.hpp"
namespace dc {
namespace {
const V graphite{.052f, .064f, .067f}, gunmetal{.15f, .18f, .18f}, nickel{.41f, .42f, .36f},
    ivory{.57f, .52f, .38f}, red{.48f, .12f, .046f}, aqua{.13f, .31f, .29f}, lens{1, .125f, .015f};
Frame faceOut() {
    return {{-1, 0, 0}, {0, 1, 0}, {0, 0, -1}};
}
void joint(Assembly &a, V p, float d, float span) {
    Frame axis = axes({1, 0, 0});
    a.put(Mesh::Bellows, p, {d, d, span}, graphite, Rubber, axis);
    for (float k : {-1.f, 1.f}) {
        a.put(Mesh::Tube, p + V{k * (span * .5f + .004f), 0, 0}, {d * .85f, d * .85f, .026f}, gunmetal, Steel,
              axis);
        a.put(Mesh::Ring, p + V{k * (span * .5f + .019f), 0, 0}, {d * .68f, d * .68f, .014f}, nickel, Steel,
              axis);
    }
}
void eye(Assembly &a, V p, float d, V glow) {
    a.put(Mesh::Horn, p, {d, d, .093f}, graphite, Steel);
    a.put(Mesh::Ball, p + V{0, 0, .045f}, {d * .68f, d * .68f, .034f}, V{.053f, .039f, .03f}, Glass);
    a.put(Mesh::Tube, p + V{0, 0, .064f}, {d * .43f, d * .43f, .009f}, glow, Lamp, {}, 3.7f);
    a.put(Mesh::Ring, p + V{0, 0, .052f}, {d * .83f, d * .83f, .017f}, nickel, Steel);
}
// Braided conduits are swept along a cubic with collars at the two sockets.
void conduit(Assembly &a, V p, V b, V c, V q, float d) {
    V last = p;
    for (int j = 1; j <= 8; j++) {
        float t = j / 8.f, u = 1 - t;
        V v = p * (u * u * u) + b * (3 * t * u * u) + c * (3 * t * t * u) + q * (t * t * t);
        a.strut(last, v, d, d, graphite, Mesh::Tube, Rubber);
        if (j == 1 || j == 8)
            a.strut(lerp(last, v, .15f), lerp(last, v, .80f), d * 1.35f, d * 1.35f, nickel);
        last = v;
    }
}
// A load path through four joints. The feet have separate contact pads, the
// standing piston attaches off the knee axis, and only the swing foot lifts.
void leg(Assembly &a, V hip, V knee, V hock, V foot, float girth, V enamel) {
    a.strut(hip, knee, .21f * girth, .24f * girth, enamel, Mesh::Femur, Enamel);
    a.strut(hip + V{.042f, 0, -.06f}, knee + V{.04f, .015f, -.075f}, .045f, .045f, nickel);
    joint(a, knee, .16f * girth, .21f * girth);
    a.strut(knee, hock, .095f * girth, .095f * girth, nickel, Mesh::Tube);
    a.strut(lerp(knee, hock, .05f) + V{0, 0, .035f}, lerp(knee, hock, .78f) + V{0, 0, .04f}, .18f * girth,
            .15f * girth, enamel, Mesh::Greave, Enamel);
    a.strut(lerp(knee, hock, .20f) + V{0, 0, .091f}, lerp(knee, hock, .57f) + V{0, 0, .089f}, .064f * girth,
            .029f, gunmetal, Mesh::Greave);
    a.strut(hock + V{0, 0, -.035f}, lerp(knee, hock, .37f) + V{0, 0, -.045f}, .052f, .052f, graphite,
            Mesh::Bellows, Rubber);
    joint(a, hock, .108f * girth, .14f * girth);
    a.strut(hock, foot + V{0, .036f, -.025f}, .12f * girth, .105f * girth, graphite, Mesh::Greave, Steel);
    for (int toe : {-1, 1})
        a.put(Mesh::Talon, foot + V{toe * .053f * girth, 0, .068f}, {.105f * girth, .12f * girth, .31f * girth},
              toe < 0 ? gunmetal : enamel, Enamel, rotation(toe * .145f));
}
void vents(Assembly &a, V p, int count, float span) {
    for (int i = 0; i < count; i++)
        a.put(Mesh::Bevel, p + V{0, i * .028f, 0}, {span, .013f, .029f}, graphite, Steel, rotation(0, -.23f));
}
} // namespace
void patrolModel(Visuals &out, const Enemy &e, float alpha) {
    const auto &motion=e.motion;
    const auto &prev=motion.previous, &pose=motion.pose;
    float pelvis=motion.initialized?angleMix(prev.pelvisYaw,pose.pelvisYaw,alpha):e.yaw;
    Assembly a{out,
               lerp(e.previousPosition, e.b.p, alpha),
               rotation(pelvis),
               e.b.height / 1.95f,
               uint64_t(100 + e.id) << 16,
               false};
    float recoil = sat(e.flash / .095f),
          flinch = sat((e.alert - 1.17f) * 4.3f);
    V ride{mix(prev.weight,pose.weight,alpha),mix(prev.lift,pose.lift,alpha),-.064f*flinch};
    bool heavy = e.type == 2, scout = e.type == 1;
    V base = (heavy ? V{0, 1.06f, -.020f} : scout ? V{0, 1.09f, -.035f} : V{0, 1.06f, -.055f}) + ride;
    int legs = heavy ? 4 : scout ? 3 : 2;
    const bool alternate=e.duelist&&e.id==4;
    const V cobalt{.075f,.18f,.36f};
    V enamel = heavy ? red : scout ? aqua : alternate?cobalt:ivory;
    for (int j = 0; j < legs; j++) {
        int k = j % 2 ? -1 : 1;
        V hip, knee, hock, foot;
        V pole{k*.23f,0,1};
        if (heavy) {
            float z = j < 2 ? .225f : -.27f;
            hip = base + V{k * .22f, -.07f, z};
            foot = {k * .435f, .079f, z + .04f};
        } else if (scout) {
            V radial = j == 2 ? V{0, 0, -1} : V{k * .85f, 0, .53f};
            hip = base + radial * .17f;
            pole=radial;
            foot = radial * .51f + V{0, .067f, 0};
        } else {
            hip = base + V{k * .18f, -.13f, .025f};
            foot = {k * .266f, .067f, .085f};
        }
        if(motion.initialized){
            const auto &f=motion.feet[j];
            V d=(lerp(f.previous,f.p,alpha)-a.origin)/a.scale;
            foot={dot(d,a.basis.r),d.y,dot(d,a.basis.f)};
        }
        // The heel piston follows the planted toes. Solve the knee in its
        // anatomical bending plane instead of translating three rigid struts.
        hock=foot+V{0,.24f,0}-pole*.15f;
        V axis=unit(hock-hip), bend=unit(pole-axis*dot(pole,axis));
        float span=len(hock-hip), half=span*.50f, link=scout?.49f:heavy?.44f:.40f;
        knee=lerp(hip,hock,.5f)+bend*std::sqrt(std::max(.004f,link*link-half*half));
        leg(a, hip, knee, hock, foot, heavy ? 1.12f : scout ? .74f : 1, enamel);
    }
    // Aim independently above the suspension; banking an entire assembly
    // about its origin would rotate the soles off the floor.
    V pivot=a.origin+a.basis.apply(base*a.scale);
    float aimYaw=motion.initialized?angleMix(prev.turretYaw,pose.turretYaw,alpha):e.yaw;
    float pitch=mix(prev.turretPitch,pose.turretPitch,alpha)*(heavy?.55f:.79f)+
                mix(prev.pitch,pose.pitch,alpha)+recoil*.045f-flinch*.061f;
    a.basis=rotation(aimYaw,pitch);
    float roll=mix(prev.roll,pose.roll,alpha);
    V right=a.basis.r;
    a.basis.r=right*std::cos(roll)+a.basis.u*std::sin(roll);
    a.basis.u=a.basis.u*std::cos(roll)-right*std::sin(roll);
    a.origin=pivot-a.basis.apply(base*a.scale);
    V muzzle{};
    if (!scout && !heavy) {
        // Breakwater: slung powerplant and forward-raked divided armour.
        a.put(Mesh::Carapace, base, {.53f, .44f, .64f}, graphite);
        a.strut(base + V{0, .01f, -.17f}, base + V{0, .35f, .040f}, .32f, .32f, gunmetal, Mesh::Bellows);
        V chest = base + V{0, .30f, .075f};
        a.put(Mesh::Carapace, chest, {.72f, .47f, .61f}, gunmetal);
        for (int s : {-1, 1}) {
            V p = chest + V{s * .184f, .027f, .06f};
            a.put(Mesh::Mantlet, p, {.373f, .45f, .57f}, alternate?cobalt:s < 0 ? ivory : V{.43f, .37f, .235f}, Enamel,
                  rotation(s * .21f, -.18f));
            a.put(Mesh::Greave, p + V{s * .101f, -.040f, .188f}, {.104f, .24f, .23f}, red, Enamel);
            a.strut(p + V{s * .056f, -.11f, -.29f}, base + V{s * .225f, -.048f, -.28f}, .121f, .121f, graphite,
                    Mesh::Bellows);
        }
        V head = chest + V{0, .286f, .113f};
        a.put(Mesh::Visor, head, {.42f, .30f, .49f}, graphite);
        a.put(Mesh::Visor, head + V{0, .082f, .028f}, {.47f, .195f, .54f}, enamel, Enamel);
        for (int s : {-1, 1}) {
            a.put(Mesh::Greave, head + V{s * .174f, -.036f, .099f}, {.092f, .155f, .29f}, gunmetal);
            conduit(a, head + V{s * .16f, -.069f, -.024f}, head + V{s * .235f, -.13f, -.095f},
                    chest + V{s * .19f, .16f, -.133f}, chest + V{s * .18f, .134f, -.165f}, .026f);
            a.put(Mesh::Mantlet, chest + V{s * .197f, -.018f, .215f}, {.259f, .251f, .224f},
                  s < 0 ? ivory : V{.40f, .326f, .208f}, Enamel, rotation(s * .24f, -.31f));
        }
        a.put(Mesh::Visor, head + V{0, .008f, .201f}, {.344f, .103f, .148f}, graphite);
        a.put(Mesh::Bevel, head + V{.037f, .004f, .264f}, {.145f, .018f, .011f}, lens, Lamp, {}, 2.8f);
        eye(a, head + V{-.115f, -.004f, .225f}, .066f, lens);
        a.put(Mesh::RifleSpine, chest + V{0, -.131f, .272f}, {.078f, .096f, .088f}, red, Enamel);
        // One service claw and one integrated pulse pod, not mirrored human arms.
        float swing=ride.x*1.9f;
        V sh = chest + V{-.32f, .015f, 0}, el = sh + V{-.095f, -.27f, -.05f+swing},
          hand = el + V{-.025f, -.17f+std::abs(swing)*.36f, .19f+swing*.6f};
        a.strut(sh, el, .15f, .16f, ivory, Mesh::Femur, Enamel);
        joint(a, el, .14f, .16f);
        a.strut(el, hand, .12f, .13f, graphite, Mesh::Greave);
        for (int s : {-1, 1})
            a.put(Mesh::Talon, hand + V{s * .046f, -.039f, .079f}, {.072f, .126f, .22f}, nickel, Steel,
                  rotation(s * .16f, -.29f));
        V pod = chest + V{.36f, -.13f, .13f - .055f * recoil};
        a.put(Mesh::Carapace, pod, {.267f, .26f, .60f}, red, Enamel);
        a.put(Mesh::HeatCage, pod + V{0, 0, .213f}, {.215f, .221f, .31f}, gunmetal);
        a.put(Mesh::Brake, pod + V{0, .008f, .39f}, {.13f, .13f, .155f}, nickel);
        muzzle = pod + V{0, .008f, .49f};
        a.put(Mesh::Tube, pod + V{0, .008f, .451f}, {.069f, .069f, .008f}, graphite);
        conduit(a, chest + V{.278f, -.13f, -.147f}, pod + V{.20f, -.17f, -.19f}, pod + V{.16f, -.19f, -.07f},
                pod + V{.087f, -.081f, .015f}, .043f);
        a.label(chest + V{-.146f, .029f, .339f}, alternate?"S4":"B7", .073f, graphite, faceOut());
    } else if (scout) {
        // Heron: three-point stance, exposed turning column, long optical bench.
        a.put(Mesh::Carapace, base, {.54f, .34f, .56f}, aqua, Enamel);
        a.strut(base + V{0, .07f, -.04f}, base + V{0, .49f, .015f}, .226f, .226f, graphite, Mesh::Bellows);
        for (int s : {-1, 1})
            a.strut(base + V{s * .11f, .045f, -.08f}, base + V{s * .087f, .50f, .06f}, .041f, .041f, nickel);
        V bench = base + V{0, .51f, .012f};
        a.put(Mesh::Visor, bench, {.53f, .29f, .76f}, aqua, Enamel);
        a.put(Mesh::Carapace, bench + V{-.076f, .059f, -.024f}, {.37f, .217f, .63f}, V{.18f, .29f, .271f},
              Enamel);
        a.put(Mesh::Diffuser, bench + V{-.09f, .022f, .318f}, {.209f, .203f, .14f}, nickel, Steel);
        conduit(a, bench + V{.171f, -.078f, -.18f}, bench + V{.27f, -.18f, -.21f}, base + V{.24f, .11f, -.088f},
                base + V{.13f, .092f, -.083f}, .032f);
        a.label(base + V{.076f, .008f, .263f}, "H-3", .071f, ivory, faceOut());
        a.put(Mesh::Horn, bench + V{-.090f, .025f, .36f}, {.227f, .205f, .24f}, graphite);
        eye(a, bench + V{-.09f, .025f, .473f}, .14f, V{1, .36f, .056f});
        a.put(Mesh::Dish, bench + V{.16f, .105f, -.18f}, {.34f, .235f, .17f}, ivory, Enamel,
              rotation(.68f, .39f));
        a.strut(bench + V{-.21f, .064f, -.26f}, bench + V{-.27f, .363f, -.32f}, .015f, .015f, nickel);
        V p = bench + V{.172f, -.12f, .24f - .047f * recoil};
        a.put(Mesh::HeatCage, p, {.11f, .13f, .48f}, graphite);
        a.put(Mesh::Brake, p + V{0, .009f, .32f}, {.084f, .084f, .23f}, gunmetal);
        muzzle = p + V{0, .009f, .446f};
    } else {
        // Caisson: squat four-leg chassis. An asymmetric mantlet buries the head
        // between two independently mounted pressure vessels.
        a.put(Mesh::Carapace, base, {.87f, .46f, .90f}, gunmetal);
        V deck = base + V{0, .28f, -.025f};
        a.put(Mesh::Mantlet, deck, {.86f, .46f, .86f}, red, Enamel);
        for (int s : {-1, 1}) {
            V p = deck + V{s * .326f, .08f, -.09f};
            a.put(Mesh::Mantlet, p, {.37f, .36f, .80f}, s < 0 ? ivory : red, Enamel);
            a.put(Mesh::Horn, p + V{0, .014f, -.38f}, {.222f, .222f, .21f}, graphite, Steel,
                  rotation(pi, .18f));
            a.put(Mesh::Bellows, p + V{s * .011f, -.13f, .11f}, {.20f, .20f, .47f}, graphite);
        }
        a.put(Mesh::Visor, deck + V{0, .223f, .158f}, {.48f, .28f, .47f}, gunmetal);
        for (int j = 0; j < 3; j++)
            a.put(Mesh::Bevel, deck + V{-.099f + j * .051f, .212f, .362f}, {.019f, .068f, .026f}, lens, Lamp,
                  {}, 3.3f);
        a.put(Mesh::Mantlet, deck + V{0, .341f, .15f}, {.56f, .17f, .55f}, ivory, Enamel);
        for (int s : {-1, 1}) {
            a.put(Mesh::StockWeb, base + V{s * .373f, -.036f, .039f}, {.12f, .225f, .70f}, graphite, Steel);
            a.put(Mesh::Greave, deck + V{s * .31f, .137f, .208f}, {.27f, .207f, .37f}, s < 0 ? ivory : red,
                  Enamel, rotation(s * .17f, -.30f));
            conduit(a, deck + V{s * .38f, .008f, -.25f}, deck + V{s * .49f, -.07f, -.39f},
                    base + V{s * .48f, -.039f, -.24f}, base + V{s * .36f, -.098f, -.15f}, .043f);
        }
        V p = deck + V{.29f, -.13f, .33f - .062f * recoil};
        a.put(Mesh::HeatCage, p, {.24f, .21f, .39f}, graphite);
        for (int s : {-1, 1})
            a.put(Mesh::Brake, p + V{s * .064f, 0, .236f}, {.114f, .114f, .19f}, nickel);
        muzzle = p + V{.064f, 0, .35f};
        vents(a, deck + V{-.105f, -.13f, .397f}, 5, .18f);
    }
    if(e.flash>0)out.muzzleFlash(a.origin+a.basis.apply(muzzle*a.scale),a.basis,
                                 e.duelist?e.mind.weapon:1,e.flash/.08f,float(e.id+e.rounds));
}
} // namespace dc
