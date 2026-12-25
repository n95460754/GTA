#include "Character.h"

namespace tw {

static Vec4 col(const Vec3& c, int mat = MAT_STD) { return Vec4(c.x, c.y, c.z, matCode(mat)); }

void buildHumanoid(const Vec3& feet, float yaw, const Outfit& o, float anim, float move, int pose, std::vector<BoxInstance>& out,
                   bool umbrella, float s) {
    Mat3 R = Mat3::rotY(yaw);
    if (pose == 1) {  // lying on the ground
        Mat3 L = R * Mat3::rotX(-PI * 0.5f);
        auto P = [&](const Vec3& local) { return feet + L * (local * s) + Vec3(0, 0.15f, 0); };
        out.push_back(makeBoxR(L, P(Vec3(-0.1f, 0.45f, 0)), Vec3(0.16f, 0.9f, 0.18f) * s, col(o.pants)));
        out.push_back(makeBoxR(L, P(Vec3(0.12f, 0.45f, 0)), Vec3(0.16f, 0.9f, 0.18f) * s, col(o.pants)));
        out.push_back(makeBoxR(L, P(Vec3(0, 1.2f, 0)), Vec3(0.46f, 0.62f, 0.24f) * s, col(o.shirt)));
        out.push_back(makeBoxR(L * Mat3::rotZ(1.2f), P(Vec3(-0.4f, 1.3f, 0)), Vec3(0.12f, 0.6f, 0.12f) * s, col(o.skin, MAT_SKIN)));
        out.push_back(makeBoxR(L * Mat3::rotZ(-0.4f), P(Vec3(0.35f, 1.15f, 0)), Vec3(0.12f, 0.6f, 0.12f) * s, col(o.skin, MAT_SKIN)));
        out.push_back(makeBoxR(L, P(Vec3(0, 1.68f, 0)), Vec3(0.24f, 0.26f, 0.24f) * s, col(o.skin, MAT_SKIN)));
        return;
    }
    float swing = std::sin(anim) * 0.7f * clampf(move, 0.f, 1.2f);
    float bob = std::fabs(std::cos(anim)) * 0.05f * clampf(move, 0.f, 1.f);
    Vec3 base = feet + Vec3(0, bob, 0);
    float lean = 0;
    if (pose == 2) { lean = 1.25f; base = feet + Vec3(0, -1.0f, 0); }
    if (pose == 4) { lean = 0.5f; base = feet + Vec3(0, -0.45f, 0); }
    Mat3 B = R * Mat3::rotX(lean);
    auto P = [&](const Vec3& local) { return base + B * (local * s); };
    auto limb = [&](const Vec3& pivot, float angle, float len, const Vec3& thick, const Vec4& c, float sideAngle = 0) {
        Mat3 LR = B * Mat3::rotX(angle) * Mat3::rotZ(sideAngle);
        Vec3 center = base + B * (pivot * s) + LR * (Vec3(0, -len * 0.5f, 0) * s);
        out.push_back(makeBoxR(LR, center, Vec3(thick.x, len, thick.z) * s, c));
    };
    if (pose == 3) {  // seated: thighs forward
        limb(Vec3(-0.11f, 0.92f, 0), -1.45f, 0.45f, Vec3(0.17f, 0, 0.19f), col(o.pants));
        limb(Vec3(0.11f, 0.92f, 0), -1.45f, 0.45f, Vec3(0.17f, 0, 0.19f), col(o.pants));
    } else {
        float legSwing = pose == 2 ? std::sin(anim * 1.5f) * 0.5f : swing;
        limb(Vec3(-0.11f, 0.92f, 0), legSwing, 0.9f, Vec3(0.17f, 0, 0.19f), col(o.pants));
        limb(Vec3(0.11f, 0.92f, 0), -legSwing, 0.9f, Vec3(0.17f, 0, 0.19f), col(o.pants));
        // shoes
        Mat3 l1 = B * Mat3::rotX(legSwing), l2 = B * Mat3::rotX(-legSwing);
        out.push_back(makeBoxR(l1, base + B * (Vec3(-0.11f, 0.92f, 0) * s) + l1 * (Vec3(0, -0.88f, 0.05f) * s), Vec3(0.18f, 0.08f, 0.3f) * s, col(Vec3(0.12f, 0.12f, 0.12f))));
        out.push_back(makeBoxR(l2, base + B * (Vec3(0.11f, 0.92f, 0) * s) + l2 * (Vec3(0, -0.88f, 0.05f) * s), Vec3(0.18f, 0.08f, 0.3f) * s, col(Vec3(0.12f, 0.12f, 0.12f))));
    }
    // torso + hips
    out.push_back(makeBoxR(B, P(Vec3(0, 0.95f, 0)), Vec3(0.42f, 0.16f, 0.24f) * s, col(o.pants)));
    Vec3 torsoCol = o.jacket ? o.shirt * 0.5f : o.shirt;
    out.push_back(makeBoxR(B, P(Vec3(0, 1.26f, 0)), Vec3(0.46f, 0.5f, 0.25f) * s, col(torsoCol)));
    if (o.jacket) out.push_back(makeBoxR(B, P(Vec3(0, 1.3f, 0.11f)), Vec3(0.16f, 0.4f, 0.05f) * s, col(o.shirt)));
    // arms
    Vec4 armC = o.jacket ? col(torsoCol) : col(o.skin, MAT_SKIN);
    if (pose == 5) {  // aiming: right arm forward
        limb(Vec3(0.29f, 1.48f, 0), -PI * 0.5f, 0.6f, Vec3(0.12f, 0, 0.12f), armC);
        limb(Vec3(-0.29f, 1.48f, 0), -PI * 0.42f, 0.6f, Vec3(0.12f, 0, 0.12f), armC, -0.35f);
        out.push_back(makeBoxR(B, P(Vec3(0.27f, 1.5f, 0.68f)), Vec3(0.07f, 0.14f, 0.24f) * s, col(Vec3(0.08f, 0.08f, 0.09f), MAT_METAL)));
    } else if (pose == 3) {
        limb(Vec3(0.29f, 1.48f, 0), -1.1f, 0.6f, Vec3(0.12f, 0, 0.12f), armC);
        limb(Vec3(-0.29f, 1.48f, 0), -1.1f, 0.6f, Vec3(0.12f, 0, 0.12f), armC);
    } else if (umbrella) {
        limb(Vec3(0.29f, 1.48f, 0), -PI * 0.75f, 0.6f, Vec3(0.12f, 0, 0.12f), armC);
        limb(Vec3(-0.29f, 1.48f, 0), swing * 0.6f, 0.6f, Vec3(0.12f, 0, 0.12f), armC);
        Vec3 h = P(Vec3(0.3f, 1.95f, 0.35f));
        out.push_back(makeBox(h + Vec3(0, 0.45f, 0), Vec3(0.04f, 0.9f, 0.04f), 0, col(Vec3(0.2f, 0.2f, 0.2f))));
        out.push_back(makeBox(h + Vec3(0, 0.95f, 0), Vec3(1.1f, 0.12f, 1.1f), yaw + 0.785f, col(o.hatColor * 0.6f)));
    } else {
        limb(Vec3(0.29f, 1.48f, 0), -swing * 0.8f, 0.6f, Vec3(0.12f, 0, 0.12f), armC);
        limb(Vec3(-0.29f, 1.48f, 0), swing * 0.8f, 0.6f, Vec3(0.12f, 0, 0.12f), armC);
    }
    // head
    out.push_back(makeBoxR(B, P(Vec3(0, 1.62f, 0)), Vec3(0.1f, 0.1f, 0.1f) * s, col(o.skin, MAT_SKIN)));
    out.push_back(makeBoxR(B, P(Vec3(0, 1.76f, 0.01f)), Vec3(0.24f, 0.26f, 0.25f) * s, col(o.skin, MAT_SKIN)));
    if (o.hat) out.push_back(makeBoxR(B, P(Vec3(0, 1.92f, 0.03f)), Vec3(0.28f, 0.08f, 0.34f) * s, col(o.hatColor)));
    else out.push_back(makeBoxR(B, P(Vec3(0, 1.9f, -0.02f)), Vec3(0.26f, 0.06f, 0.26f) * s, col(o.hair)));
    if (o.sunglasses) out.push_back(makeBoxR(B, P(Vec3(0, 1.78f, 0.13f)), Vec3(0.22f, 0.05f, 0.02f) * s, col(Vec3(0.02f, 0.02f, 0.02f), MAT_GLASS)));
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
