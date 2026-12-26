#include "Character.h"

namespace tw {

static Vec4 col(const Vec3& c, int mat = MAT_STD) { return Vec4(c.x, c.y, c.z, matCode(mat)); }

void buildHumanoid(const Vec3& feet, float yaw, const Outfit& o, float anim, float move, int pose, std::vector<BoxInstance>& out,
                   bool umbrella, float s) {
    Mat3 R = Mat3::rotY(yaw);
    if (pose == 1 || pose == 6) {  // 1: lying on the ground (face up), 6: skydiving (face down, limbs spread)
        Mat3 L = R * Mat3::rotX(pose == 6 ? PI * 0.5f : -PI * 0.5f);
        Vec3 off = pose == 6 ? Vec3(0, 1.0f, 0) : Vec3(0, 0.15f, 0);
        auto P = [&](const Vec3& local) { return feet + L * (local * s) + off; };
        out.push_back(makeBoxR(L, P(Vec3(-0.1f, 0.45f, 0)), Vec3(0.16f, 0.9f, 0.18f) * s, col(o.pants)));
        out.push_back(makeBoxR(L, P(Vec3(0.12f, 0.45f, 0)), Vec3(0.16f, 0.9f, 0.18f) * s, col(o.pants)));
        out.push_back(makeBoxR(L, P(Vec3(0, 1.2f, 0)), Vec3(0.46f, 0.62f, 0.24f) * s, col(o.shirt)));
        out.push_back(makeBoxR(L * Mat3::rotZ(1.2f), P(Vec3(-0.4f, 1.3f, 0)), Vec3(0.12f, 0.6f, 0.12f) * s, col(o.skin, MAT_SKIN)));
        out.push_back(makeBoxR(L * Mat3::rotZ(-0.4f), P(Vec3(0.35f, 1.15f, 0)), Vec3(0.12f, 0.6f, 0.12f) * s, col(o.skin, MAT_SKIN)));
        out.push_back(makeBoxR(L, P(Vec3(0, 1.68f, 0)), Vec3(0.24f, 0.26f, 0.24f) * s, col(o.skin, MAT_SKIN)));
        return;
    }
    float m = clampf(move, 0.f, 1.3f);
    float swing = std::sin(anim) * 0.65f * m;
    float bob = std::fabs(std::cos(anim)) * 0.05f * clampf(move, 0.f, 1.f);
    Vec3 base = feet + Vec3(0, bob, 0);
    float lean = m > 1.f ? 0.12f : 0.f;
    if (pose == 2) { lean = 1.25f; base = feet + Vec3(0, -1.0f, 0); }
    if (pose == 4) { lean = 0.5f; base = feet + Vec3(0, -0.45f, 0); }
    Mat3 B = R * Mat3::rotX(lean);
    auto P = [&](const Vec3& local) { return base + B * (local * s); };
    Vec4 skin = col(o.skin, MAT_SKIN);
    Vec4 shoe = col(Vec3(0.1f, 0.1f, 0.11f));
    // Two-segment limb: upper rotates a1 about the pivot, lower bends a further a2 at the joint.
    auto chain = [&](const Vec3& pivot, float a1, float l1, float a2, float l2, const Vec3& t1, const Vec3& t2, const Vec4& c1,
                     const Vec4& c2, float side, bool foot, bool hand) {
        Mat3 R1 = B * Mat3::rotZ(side) * Mat3::rotX(a1);
        Vec3 j0 = base + B * (pivot * s);
        out.push_back(makeBoxR(R1, j0 + R1 * (Vec3(0, -l1 * 0.5f, 0) * s), Vec3(t1.x, l1 + 0.04f, t1.z) * s, c1));
        Vec3 j1 = j0 + R1 * (Vec3(0, -l1, 0) * s);
        Mat3 R2 = R1 * Mat3::rotX(a2);
        out.push_back(makeBoxR(R2, j1 + R2 * (Vec3(0, -l2 * 0.5f, 0) * s), Vec3(t2.x, l2 + 0.03f, t2.z) * s, c2));
        Vec3 end = j1 + R2 * (Vec3(0, -l2, 0) * s);
        if (foot) out.push_back(makeBoxR(R2 * Mat3::rotX(-a1 - a2), end + (R2 * Mat3::rotX(-a1 - a2)) * (Vec3(0, 0.03f, 0.06f) * s), Vec3(0.13f, 0.09f, 0.28f) * s, shoe));
        if (hand) out.push_back(makeBoxR(R2, end + R2 * (Vec3(0, -0.06f, 0) * s), Vec3(0.08f, 0.13f, 0.1f) * s, skin));
    };
    Vec4 pantsC = col(o.pants), shirtC = col(o.jacket ? o.shirt * 0.5f : o.shirt);
    Vec4 sleeve = o.jacket ? shirtC : skin;
    // Legs (thigh + shin with knee bend on the back swing).
    if (pose == 3) {
        chain(Vec3(-0.1f, 0.92f, 0), -1.45f, 0.45f, 1.45f, 0.45f, Vec3(0.16f, 0, 0.18f), Vec3(0.13f, 0, 0.14f), pantsC, pantsC, 0, true, false);
        chain(Vec3(0.1f, 0.92f, 0), -1.45f, 0.45f, 1.45f, 0.45f, Vec3(0.16f, 0, 0.18f), Vec3(0.13f, 0, 0.14f), pantsC, pantsC, 0, true, false);
    } else {
        float ls = pose == 2 ? std::sin(anim * 1.5f) * 0.5f : swing;
        float k1 = std::max(0.f, std::sin(anim)) * 0.9f * m, k2 = std::max(0.f, -std::sin(anim)) * 0.9f * m;
        chain(Vec3(-0.1f, 0.92f, 0), -ls, 0.46f, k2, 0.46f, Vec3(0.16f, 0, 0.18f), Vec3(0.13f, 0, 0.14f), pantsC, pantsC, 0, true, false);
        chain(Vec3(0.1f, 0.92f, 0), ls, 0.46f, k1, 0.46f, Vec3(0.16f, 0, 0.18f), Vec3(0.13f, 0, 0.14f), pantsC, pantsC, 0, true, false);
    }
    // Pelvis, waist, chest (V-taper), shoulders, neck, head.
    out.push_back(makeBoxR(B, P(Vec3(0, 0.96f, 0)), Vec3(0.38f, 0.16f, 0.22f) * s, pantsC));
    out.push_back(makeBoxR(B, P(Vec3(0, 1.03f, 0)), Vec3(0.39f, 0.04f, 0.23f) * s, col(Vec3(0.12f, 0.1f, 0.08f))));  // belt
    out.push_back(makeBoxR(B, P(Vec3(0, 1.15f, 0)), Vec3(0.36f, 0.22f, 0.21f) * s, shirtC));
    out.push_back(makeBoxR(B, P(Vec3(0, 1.36f, 0.01f)), Vec3(0.44f, 0.24f, 0.25f) * s, shirtC));
    out.push_back(makeBoxR(B, P(Vec3(0, 1.49f, 0)), Vec3(0.48f, 0.08f, 0.22f) * s, shirtC));
    if (o.jacket) {
        out.push_back(makeBoxR(B, P(Vec3(0, 1.32f, 0.12f)), Vec3(0.14f, 0.34f, 0.03f) * s, col(o.shirt)));
        out.push_back(makeBoxR(B, P(Vec3(0, 1.33f, 0.135f)), Vec3(0.04f, 0.28f, 0.02f) * s, col(Vec3(0.5f, 0.08f, 0.1f))));
    }
    // Arms (upper arm + forearm with elbow bend; hands).
    if (pose == 5) {
        chain(Vec3(0.27f, 1.47f, 0), -PI * 0.5f, 0.3f, 0.f, 0.28f, Vec3(0.11f, 0, 0.11f), Vec3(0.09f, 0, 0.09f), sleeve, skin, 0, false, true);
        chain(Vec3(-0.27f, 1.47f, 0), -PI * 0.4f, 0.3f, -0.25f, 0.28f, Vec3(0.11f, 0, 0.11f), Vec3(0.09f, 0, 0.09f), sleeve, skin, -0.45f, false, true);
        out.push_back(makeBoxR(B, P(Vec3(0.27f, 1.5f, 0.72f)), Vec3(0.06f, 0.13f, 0.22f) * s, col(Vec3(0.08f, 0.08f, 0.09f), MAT_METAL)));
    } else if (pose == 3) {
        chain(Vec3(0.27f, 1.47f, 0), -0.7f, 0.3f, -0.6f, 0.28f, Vec3(0.11f, 0, 0.11f), Vec3(0.09f, 0, 0.09f), sleeve, skin, 0, false, true);
        chain(Vec3(-0.27f, 1.47f, 0), -0.7f, 0.3f, -0.6f, 0.28f, Vec3(0.11f, 0, 0.11f), Vec3(0.09f, 0, 0.09f), sleeve, skin, 0, false, true);
    } else if (umbrella) {
        chain(Vec3(0.27f, 1.47f, 0), -0.9f, 0.3f, -1.3f, 0.28f, Vec3(0.11f, 0, 0.11f), Vec3(0.09f, 0, 0.09f), sleeve, skin, 0, false, true);
        chain(Vec3(-0.27f, 1.47f, 0), swing * 0.6f, 0.3f, -0.2f, 0.28f, Vec3(0.11f, 0, 0.11f), Vec3(0.09f, 0, 0.09f), sleeve, skin, -0.08f, false, true);
        Vec3 h = P(Vec3(0.28f, 1.55f, 0.42f));
        out.push_back(makeBox(h + Vec3(0, 0.55f, 0), Vec3(0.03f, 1.1f, 0.03f), 0, col(Vec3(0.2f, 0.2f, 0.2f))));
        for (int k = 0; k < 4; k++)
            out.push_back(makeBoxR(Mat3::rotY(yaw + k * PI * 0.5f) * Mat3::rotX(0.35f), h + Vec3(0, 1.0f, 0) + Mat3::rotY(yaw + k * PI * 0.5f) * Vec3(0, 0, 0.3f), Vec3(0.85f, 0.03f, 0.62f), col(o.hatColor * 0.6f)));
    } else {
        float bend = -0.25f - 0.6f * m;
        chain(Vec3(0.27f, 1.47f, 0), -swing * 0.8f, 0.3f, bend, 0.28f, Vec3(0.11f, 0, 0.11f), Vec3(0.09f, 0, 0.09f), sleeve, skin, 0.06f, false, true);
        chain(Vec3(-0.27f, 1.47f, 0), swing * 0.8f, 0.3f, bend, 0.28f, Vec3(0.11f, 0, 0.11f), Vec3(0.09f, 0, 0.09f), sleeve, skin, -0.06f, false, true);
    }
    out.push_back(makeBoxR(B, P(Vec3(0, 1.58f, 0)), Vec3(0.1f, 0.1f, 0.1f) * s, skin));
    out.push_back(makeBoxR(B, P(Vec3(0, 1.75f, 0.01f)), Vec3(0.21f, 0.25f, 0.23f) * s, skin));
    out.push_back(makeBoxR(B, P(Vec3(0, 1.7f, 0.11f)), Vec3(0.05f, 0.06f, 0.05f) * s, skin));  // nose
    out.push_back(makeBoxR(B, P(Vec3(-0.11f, 1.75f, 0)), Vec3(0.03f, 0.07f, 0.05f) * s, skin));
    out.push_back(makeBoxR(B, P(Vec3(0.11f, 1.75f, 0)), Vec3(0.03f, 0.07f, 0.05f) * s, skin));
    if (!o.sunglasses) {
        out.push_back(makeBoxR(B, P(Vec3(-0.05f, 1.78f, 0.122f)), Vec3(0.035f, 0.02f, 0.01f) * s, col(Vec3(0.05f, 0.04f, 0.04f))));
        out.push_back(makeBoxR(B, P(Vec3(0.05f, 1.78f, 0.122f)), Vec3(0.035f, 0.02f, 0.01f) * s, col(Vec3(0.05f, 0.04f, 0.04f))));
    }
    if (o.hat) {
        out.push_back(makeBoxR(B, P(Vec3(0, 1.9f, 0)), Vec3(0.24f, 0.1f, 0.25f) * s, col(o.hatColor)));
        out.push_back(makeBoxR(B, P(Vec3(0, 1.86f, 0.15f)), Vec3(0.22f, 0.025f, 0.14f) * s, col(o.hatColor)));
    } else {
        out.push_back(makeBoxR(B, P(Vec3(0, 1.89f, -0.02f)), Vec3(0.23f, 0.06f, 0.25f) * s, col(o.hair)));
        out.push_back(makeBoxR(B, P(Vec3(0, 1.78f, -0.1f)), Vec3(0.22f, 0.18f, 0.05f) * s, col(o.hair)));
    }
    if (o.sunglasses) out.push_back(makeBoxR(B, P(Vec3(0, 1.78f, 0.125f)), Vec3(0.2f, 0.05f, 0.02f) * s, col(Vec3(0.02f, 0.02f, 0.02f), MAT_GLASS)));
}

Outfit randomOutfit(PedType t, Rng& rng) {
    Outfit o;
    static const Vec3 skins[] = {{0.95f, 0.78f, 0.65f}, {0.85f, 0.65f, 0.5f}, {0.7f, 0.5f, 0.35f}, {0.5f, 0.34f, 0.22f}, {0.35f, 0.24f, 0.16f}, {0.92f, 0.72f, 0.58f}};
    static const Vec3 hairs[] = {{0.08f, 0.06f, 0.05f}, {0.3f, 0.2f, 0.1f}, {0.75f, 0.6f, 0.35f}, {0.5f, 0.5f, 0.5f}, {0.6f, 0.25f, 0.1f}};
    static const Vec3 bright[] = {{0.95f, 0.4f, 0.5f}, {0.3f, 0.75f, 0.85f}, {0.98f, 0.85f, 0.3f}, {0.5f, 0.85f, 0.5f}, {0.95f, 0.6f, 0.25f}, {0.75f, 0.5f, 0.9f}, {0.98f, 0.98f, 0.98f}};
    static const Vec3 muted[] = {{0.2f, 0.22f, 0.28f}, {0.85f, 0.85f, 0.85f}, {0.35f, 0.38f, 0.45f}, {0.55f, 0.5f, 0.42f}, {0.15f, 0.15f, 0.16f}};
    o.skin = skins[rng.irange(0, 5)];
    o.hair = hairs[rng.irange(0, 4)];
    switch (t) {
        case PedType::Worker: o.shirt = muted[rng.irange(0, 4)]; o.pants = Vec3(0.15f, 0.16f, 0.2f); o.jacket = rng.chance(0.6f); break;
        case PedType::Tourist: o.shirt = bright[rng.irange(0, 6)]; o.pants = Vec3(0.85f, 0.8f, 0.65f); o.hat = rng.chance(0.5f); o.sunglasses = rng.chance(0.6f); break;
        case PedType::Jogger: o.shirt = bright[rng.irange(0, 6)]; o.pants = Vec3(0.1f, 0.1f, 0.12f); o.hat = rng.chance(0.3f); break;
        case PedType::Partygoer: o.shirt = bright[rng.irange(0, 6)] * 1.05f; o.pants = muted[rng.irange(0, 4)]; o.sunglasses = rng.chance(0.3f); break;
        case PedType::Police: o.shirt = Vec3(0.12f, 0.18f, 0.35f); o.pants = Vec3(0.1f, 0.12f, 0.2f); o.hat = true; o.hatColor = Vec3(0.1f, 0.12f, 0.2f); break;
        case PedType::Medic: o.shirt = Vec3(0.95f, 0.95f, 0.95f); o.pants = Vec3(0.2f, 0.3f, 0.5f); break;
        default: o.shirt = rng.chance(0.5f) ? bright[rng.irange(0, 6)] : muted[rng.irange(0, 4)]; o.pants = muted[rng.irange(0, 4)]; o.hat = rng.chance(0.15f); break;
    }
    o.hatColor = rng.chance(0.5f) ? Vec3(0.95f, 0.95f, 0.9f) : bright[rng.irange(0, 6)];
    return o;
}

static const char* kChat[] = {
    "DID YOU SEE THE NEW TOWER ON BAYVIEW?", "RENT WENT UP AGAIN. UNBELIEVABLE.", "THE FISH TACOS AT TACO TIDE, TRUST ME.",
    "STORM'S COMING TONIGHT, I CAN FEEL IT.", "MY COUSIN SAYS THE PORT IS HIRING.", "TRAFFIC ON THE CAUSEWAY WAS INSANE.",
    "I LEFT MY SUNGLASSES AT THE BEACH. AGAIN.", "CLUB PULSE IS PACKED EVERY NIGHT NOW.", "THEY'RE STILL FIXING THAT POTHOLE?",
    "HOT TODAY. HOTTER TOMORROW.", "YOU GOING TO THE GAME SATURDAY?", "MY BOSS WANTS IT DONE BY FRIDAY.",
    "SAW A GATOR IN THE MARSH, NO JOKE.", "THE SUNSET LAST NIGHT WAS UNREAL.", "I'M THINKING OF BUYING A BOAT.",
};
static const char* kShout[] = {"HEY! WATCH IT!", "WHOA, SLOW DOWN!", "ARE YOU CRAZY?!", "SOMEBODY CALL THE COPS!", "RUN!", "WHAT IS WRONG WITH YOU?!"};
const char* pedChatLine(int i) { return kChat[(i % pedChatLineCount() + pedChatLineCount()) % pedChatLineCount()]; }
int pedChatLineCount() { return (int)(sizeof(kChat) / sizeof(kChat[0])); }
const char* pedShout(int i) { return kShout[(i % pedShoutCount() + pedShoutCount()) % pedShoutCount()]; }
int pedShoutCount() { return (int)(sizeof(kShout) / sizeof(kShout[0])); }

}  // namespace tw
