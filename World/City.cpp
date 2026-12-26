#include "City.h"
#include <thread>
#include <algorithm>
#include <cstdio>

namespace tw {

const char* districtName(District d) {
    switch (d) {
        case District::Ocean: return "Gulf of Coralina";
        case District::Beach: return "Solmar Beach";
        case District::OceanStrip: return "Ocean Strip";
        case District::Downtown: return "Downtown Solmar";
        case District::Residential: return "Palmetto Heights";
        case District::Suburb: return "Sunset Grove";
        case District::Port: return "Port Ravello";
        case District::Industrial: return "Ironside";
        case District::Airport: return "Solmar International";
        case District::Swamp: return "Sawgrass Marsh";
        case District::Forest: return "Cypress Hollow";
        case District::Town: return "Gator Point";
        case District::Island: return "Keystone Isle";
        default: return "?";
    }
}

const char* poiLabel(POIType t) {
    switch (t) {
        case POIType::Motel: return "H"; case POIType::Penthouse: return "P"; case POIType::ClothingStore: return "C";
        case POIType::Restaurant: return "F"; case POIType::Garage: return "G"; case POIType::GunShop: return "A";
        case POIType::Hospital: return "+"; case POIType::PoliceStation: return "*"; case POIType::GasStation: return "$";
        case POIType::Marina: return "B"; case POIType::Helipad: return "^"; case POIType::Nightclub: return "N";
        case POIType::Diner: return "M"; default: return "?";
    }
}

// ---------------------------------------------------------------------------------------------
// Layout
static constexpr float ISLAND_X0 = 2400, ISLAND_X1 = 2700, ISLAND_Z0 = 800, ISLAND_Z1 = 1400;
static const Vec3 kDowntownCenter(1450, 0, 1250);

float City::coastX(float z) const { return 2050.f + 120.f * std::sin(z * 0.0045f) + 60.f * std::sin(z * 0.011f + 1.f); }

void City::classify() {
    districts_.assign(G * G, District::Ocean);
    for (int cz = 0; cz < G; cz++)
        for (int cx = 0; cx < G; cx++) {
            float xc = (cx + 0.5f) * CELL, zc = (cz + 0.5f) * CELL;
            bool island = xc > ISLAND_X0 && xc < ISLAND_X1 && zc > ISLAND_Z0 && zc < ISLAND_Z1;
            District d;
            if (island) d = District::Island;
            else if (xc > coastX(zc)) d = District::Ocean;
            else if (xc + CELL > coastX(zc)) d = District::Beach;
            else if (xc + 2 * CELL > coastX(zc) && zc < 2150) d = District::OceanStrip;
            else if (distXZ(Vec3(xc, 0, zc), kDowntownCenter) < 380.f) d = District::Downtown;
            else if (xc > 1500 && zc > 2200) d = District::Port;
            else if (zc > 2150 && xc > 700) d = District::Industrial;
            else if (xc < 850 && zc < 750) d = District::Airport;
            else if (xc < 650 && zc >= 2200) d = District::Forest;
            else if (xc < 650 && zc >= 750) d = distXZ(Vec3(xc, 0, zc), Vec3(350, 0, 1650)) < 190.f ? District::Town : District::Swamp;
            else d = distXZ(Vec3(xc, 0, zc), kDowntownCenter) > 850.f ? District::Suburb : District::Residential;
            districts_[cz * G + cx] = d;
        }
}

District City::district(int cx, int cz) const {
    if (cx < 0 || cz < 0 || cx >= G || cz >= G) return cx >= G ? District::Ocean : District::Forest;
    return districts_[cz * G + cx];
}
District City::districtAt(float x, float z) const { return district((int)std::floor(x / CELL), (int)std::floor(z / CELL)); }
bool City::landCell(int cx, int cz) const {
    if (cx < 0 || cz < 0 || cx >= G || cz >= G) return false;
    return district(cx, cz) != District::Ocean;
}

void City::buildRoads() {
    int N = G + 1;
    segX_.assign(N * N, 0); segZ_.assign(N * N, 0); bridgeX_.assign(N * N, 0);
    auto sparse = [&](District d) { return d == District::Swamp || d == District::Forest; };
    for (int j = 0; j <= G; j++)
        for (int i = 0; i <= G; i++) {
            // +X segment between nodes (i,j)-(i+1,j): borders cells (i,j-1) and (i,j).
            if (i < G) {
                District a = district(i, j - 1), b = district(i, j);
                bool ok = landCell(i, j - 1) && landCell(i, j);
                if (a == District::Beach && b == District::Beach) ok = false;
                if (a == District::Airport && b == District::Airport) ok = false;
                if ((sparse(a) || sparse(b)) && j % 3 != 0) ok = false;
                segX_[nodeIndex(i, j)] = ok;
            }
            if (j < G) {
                District a = district(i - 1, j), b = district(i, j);
                bool ok = landCell(i - 1, j) && landCell(i, j);
                if (a == District::Beach && b == District::Beach) ok = false;
                if (a == District::Airport && b == District::Airport) ok = false;
                if ((sparse(a) || sparse(b)) && i % 3 != 0) ok = false;
                segZ_[nodeIndex(i, j)] = ok;
            }
        }
    // Causeway bridge to Keystone Isle along row BRIDGE_ROW.
    int islandI = (int)(ISLAND_X0 / CELL);
    int start = islandI;
    while (start > 0 && !(landCell(start - 1, BRIDGE_ROW - 1) && landCell(start - 1, BRIDGE_ROW))) start--;
    for (int i = start - 1; i < islandI; i++) {
        if (i < 0) continue;
        if (!segX_[nodeIndex(i, BRIDGE_ROW)]) { segX_[nodeIndex(i, BRIDGE_ROW)] = 1; bridgeX_[nodeIndex(i, BRIDGE_ROW)] = 1; }
    }
    nodes.assign(N * N, RoadNode());
    for (int j = 0; j <= G; j++)
        for (int i = 0; i <= G; i++) {
            RoadNode& n = nodes[nodeIndex(i, j)];
            n.pos = Vec3(i * CELL, ROAD_Y, j * CELL);
            if (i < G && segX_[nodeIndex(i, j)]) n.nb[0] = nodeIndex(i + 1, j);
            if (i > 0 && segX_[nodeIndex(i - 1, j)]) n.nb[1] = nodeIndex(i - 1, j);
            if (j < G && segZ_[nodeIndex(i, j)]) n.nb[2] = nodeIndex(i, j + 1);
            if (j > 0 && segZ_[nodeIndex(i, j - 1)]) n.nb[3] = nodeIndex(i, j - 1);
        }
    signalNodes.clear();
    for (int k = 0; k < (int)nodes.size(); k++) {
        nodes[k].signal = nodes[k].degree() >= 3;
        if (nodes[k].signal) signalNodes.push_back(k);
    }
}

bool City::segmentExists(int i, int j, int dir) const {
    if (i < 0 || j < 0 || i > G || j > G) return false;
    return dir == 0 ? segX_[nodeIndex(i, j)] != 0 : segZ_[nodeIndex(i, j)] != 0;
}

bool City::onBridge(float x, float z) const {
    if (std::fabs(z - BRIDGE_ROW * CELL) > ROAD_HALF + 1.5f) return false;
    int i = (int)std::floor(x / CELL);
    if (i < 0 || i >= G) return false;
    return bridgeX_[nodeIndex(i, BRIDGE_ROW)] != 0;
}

bool City::onRoad(float x, float z) const {
    float fx = std::fmod(x, CELL), fz = std::fmod(z, CELL);
    if (fx < 0) fx += CELL;
    if (fz < 0) fz += CELL;
    int i = (int)std::floor(x / CELL), j = (int)std::floor(z / CELL);
    // Near a vertical (Z-running) road line?
    if (fx < ROAD_HALF || fx > CELL - ROAD_HALF) {
        int li = fx < ROAD_HALF ? i : i + 1;
        if (segmentExists(li, j, 2)) return true;
        if (fz < ROAD_HALF && segmentExists(li, j - 1, 2)) return true;
    }
    if (fz < ROAD_HALF || fz > CELL - ROAD_HALF) {
        int lj = fz < ROAD_HALF ? j : j + 1;
        if (segmentExists(i, lj, 0)) return true;
        if (fx < ROAD_HALF && segmentExists(i - 1, lj, 0)) return true;
    }
    return false;
}

bool City::isWater(float x, float z, float* level) const {
    if (level) *level = WATER_Y;
    for (const WaterRect& w : ponds)
        if (x > w.x0 && x < w.x1 && z > w.z0 && z < w.z1) { if (level) *level = 0.12f; return true; }
    if (x >= WORLD) return !onBridge(x, z);
    if (x < 0 || z < 0 || z >= WORLD) return false;
    int cx = (int)std::floor(x / CELL), cz = (int)std::floor(z / CELL);
    if (landCell(cx, cz)) return false;
    // Roads bordering water cells still count as solid ground.
    if (onRoad(x, z)) return false;
    return !onBridge(x, z);
}

float City::groundHeight(float x, float z) const {
    if (onBridge(x, z)) return BRIDGE_Y;
    float lvl;
    if (isWater(x, z, &lvl)) return lvl;
    if (onRoad(x, z)) return ROAD_Y;
    return LAND_Y;
}

const POI* City::findPOI(POIType t) const {
    for (const POI& p : pois) if (p.type == t) return &p;
    return nullptr;
}
const POI* City::nearestPOI(POIType t, const Vec3& pos) const {
    const POI* best = nullptr; float bd = 1e30f;
    for (const POI& p : pois)
        if (p.type == t) { float d = dist2XZ(p.pos, pos); if (d < bd) { bd = d; best = &p; } }
    return best;
}
int City::nearestNode(const Vec3& p) const {
    int best = -1; float bd = 1e30f;
    int ci = (int)std::round(p.x / CELL), cj = (int)std::round(p.z / CELL);
    for (int r = 0; r <= 4 && best < 0; r++)
        for (int j = cj - r; j <= cj + r; j++)
            for (int i = ci - r; i <= ci + r; i++) {
                if (i < 0 || j < 0 || i > G || j > G) continue;
                const RoadNode& n = nodes[nodeIndex(i, j)];
                if (n.degree() == 0) continue;
                float d = dist2XZ(n.pos, p);
                if (d < bd) { bd = d; best = nodeIndex(i, j); }
            }
    return best;
}
int City::randomRoadNodeNear(const Vec3& p, float minD, float maxD, Rng& rng) const {
    for (int tries = 0; tries < 40; tries++) {
        float a = rng.range(0, TAU), r = rng.range(minD, maxD);
        int i = (int)std::round((p.x + std::sin(a) * r) / CELL), j = (int)std::round((p.z + std::cos(a) * r) / CELL);
        if (i < 0 || j < 0 || i > G || j > G) continue;
        int k = nodeIndex(i, j);
        if (nodes[k].degree() == 0) continue;
        float d = distXZ(nodes[k].pos, p);
        if (d >= minD * 0.8f && d <= maxD * 1.2f) return k;
    }
    return -1;
}

// ---------------------------------------------------------------------------------------------
// Cell content generation
namespace {

struct CellOut {
    std::vector<BoxInstance> major, detail;
    std::vector<AABB> cols;
    std::vector<Vec3> lamps;
    std::vector<PointLight> neons;
    std::vector<ParkSpot> parking;
    std::vector<WaterRect> ponds;
    std::vector<MeshDraw> meshes;
    float maxY = 1.f;
};

inline Vec4 C(float r, float g, float b, int mat, float seed = 0) { return Vec4(r, g, b, matCode(mat, seed)); }

const Vec3 kPastels[] = {{0.95f, 0.70f, 0.74f}, {0.62f, 0.90f, 0.80f}, {0.97f, 0.92f, 0.80f}, {0.78f, 0.70f, 0.92f},
                         {0.62f, 0.80f, 0.95f}, {0.98f, 0.80f, 0.65f}, {0.95f, 0.95f, 0.93f}, {0.98f, 0.88f, 0.55f}};
const Vec3 kGlass[] = {{0.35f, 0.55f, 0.65f}, {0.30f, 0.40f, 0.55f}, {0.62f, 0.64f, 0.68f}, {0.55f, 0.45f, 0.35f},
                       {0.80f, 0.80f, 0.76f}, {0.25f, 0.45f, 0.50f}, {0.45f, 0.42f, 0.50f}};
const Vec3 kNeon[] = {{0.3f, 2.6f, 3.0f}, {3.2f, 0.45f, 1.9f}, {1.7f, 0.5f, 3.2f}, {0.5f, 3.0f, 1.2f}, {3.2f, 1.3f, 0.25f}, {3.0f, 0.3f, 0.3f}};
const Vec3 kHouse[] = {{0.96f, 0.94f, 0.88f}, {0.92f, 0.85f, 0.72f}, {0.85f, 0.88f, 0.80f}, {0.95f, 0.80f, 0.70f},
                       {0.80f, 0.86f, 0.92f}, {0.98f, 0.96f, 0.94f}, {0.90f, 0.78f, 0.80f}};
const Vec3 kContainer[] = {{0.70f, 0.18f, 0.12f}, {0.12f, 0.30f, 0.60f}, {0.15f, 0.50f, 0.25f}, {0.85f, 0.45f, 0.10f},
                           {0.45f, 0.47f, 0.50f}, {0.10f, 0.50f, 0.55f}, {0.80f, 0.75f, 0.20f}};

struct Builder {
    CellOut& o;
    Rng& rng;
    void building(const Vec3& c, const Vec3& s, const Vec4& col, bool sight = true) {
        o.major.push_back(makeBox(c, s, 0, col));
        int mat = (int)std::floor(col.w + 0.0005f);
        if (mat == MAT_BUILDING && s.y > 5.f && s.x > 6.f && s.z > 6.f) {
            // Parapet lip around the roof and a darker plinth at street level.
            float top = c.y + s.y * 0.5f;
            Vec4 lip(col.x * 0.82f, col.y * 0.82f, col.z * 0.82f, matCode(MAT_STD));
            o.detail.push_back(makeBox(Vec3(c.x, top + 0.45f, c.z - s.z * 0.5f + 0.15f), Vec3(s.x, 0.9f, 0.3f), 0, lip));
            o.detail.push_back(makeBox(Vec3(c.x, top + 0.45f, c.z + s.z * 0.5f - 0.15f), Vec3(s.x, 0.9f, 0.3f), 0, lip));
            o.detail.push_back(makeBox(Vec3(c.x - s.x * 0.5f + 0.15f, top + 0.45f, c.z), Vec3(0.3f, 0.9f, s.z), 0, lip));
            o.detail.push_back(makeBox(Vec3(c.x + s.x * 0.5f - 0.15f, top + 0.45f, c.z), Vec3(0.3f, 0.9f, s.z), 0, lip));
            if (c.y - s.y * 0.5f < 1.f)
                o.detail.push_back(makeBox(Vec3(c.x, 0.6f, c.z), Vec3(s.x + 0.12f, 1.0f, s.z + 0.12f), 0, Vec4(col.x * 0.6f, col.y * 0.6f, col.z * 0.6f, matCode(MAT_STD))));
            if (s.y > 18.f && rng.chance(0.35f)) {  // rooftop water tank on legs
                Vec3 t(c.x + rng.range(-s.x * 0.25f, s.x * 0.25f), top, c.z + rng.range(-s.z * 0.25f, s.z * 0.25f));
                for (int k = 0; k < 4; k++) o.detail.push_back(makeBox(t + Vec3(k % 2 ? 1.f : -1.f, 1.2f, k / 2 ? 1.f : -1.f), Vec3(0.2f, 2.4f, 0.2f), 0, Vec4(0.3f, 0.28f, 0.26f, matCode(MAT_METAL))));
                o.detail.push_back(makeBox(t + Vec3(0, 3.6f, 0), Vec3(2.8f, 2.6f, 2.8f), 0.4f, Vec4(0.45f, 0.35f, 0.25f, matCode(MAT_STD))));
            }
        }
        o.cols.push_back({c - s * 0.5f, c + s * 0.5f, (uint16_t)(COL_SOLID | (sight ? COL_BLOCKS_SIGHT : 0))});
        o.maxY = std::max(o.maxY, c.y + s.y * 0.5f);
    }
    void majorBox(const Vec3& c, const Vec3& s, float yaw, const Vec4& col) {
        o.major.push_back(makeBox(c, s, yaw, col));
        o.maxY = std::max(o.maxY, c.y + s.y * 0.5f);
    }
    void prop(const Vec3& c, const Vec3& s, float yaw, const Vec4& col, bool solid = false) {
        o.detail.push_back(makeBox(c, s, yaw, col));
        if (solid) {
            // Conservative AABB of the rotated box.
            float ca = std::fabs(std::cos(yaw)), sa = std::fabs(std::sin(yaw));
            Vec3 h(s.x * 0.5f * ca + s.z * 0.5f * sa, s.y * 0.5f, s.x * 0.5f * sa + s.z * 0.5f * ca);
            o.cols.push_back({c - h, c + h, (uint16_t)(COL_SOLID | COL_PROP)});
        }
        o.maxY = std::max(o.maxY, c.y + s.y * 0.5f);
    }
    void propR(const Mat3& R, const Vec3& c, const Vec3& s, const Vec4& col) {
        o.detail.push_back(makeBoxR(R, c, s, col));
        o.maxY = std::max(o.maxY, c.y + s.y * 0.5f);
    }
    void palm(const Vec3& base, float h) {
        float lean = rng.range(-0.2f, 0.2f), yaw = rng.range(0, TAU);
        Vec3 dir = forwardFromYaw(yaw);
        int segs = 7;
        Vec3 p = base;
        for (int i = 0; i < segs; i++) {
            float t = (i + 0.5f) / segs;
            Vec3 c = base + Vec3(0, h * t, 0) + dir * (lean * h * t * t);
            Mat3 R = Mat3::rotY(yaw + i * 0.4f) * Mat3::rotX(lean * 1.6f * t);
            float w = 0.5f - 0.18f * t;
            float shade = (i % 2) ? 0.9f : 1.f;
            propR(R, c, Vec3(w, h / segs + 0.05f, w), C(0.62f * shade, 0.53f * shade, 0.42f * shade, MAT_BARK));
        }
        p = base + Vec3(0, h, 0) + dir * (lean * h);
        int fronds = 11;
        for (int i = 0; i < fronds; i++) {
            float a = yaw + i * TAU / fronds + rng.range(-0.15f, 0.15f);
            float up = rng.range(-0.25f, 0.15f);
            float len1 = rng.range(2.0f, 2.6f), len2 = rng.range(1.8f, 2.4f);
            Vec4 g = C(0.16f + rng.f() * 0.08f, 0.40f + rng.f() * 0.12f, 0.12f, MAT_FOLIAGE);
            Mat3 R1 = Mat3::rotY(a) * Mat3::rotX(up);
            Vec3 c1 = p + R1 * Vec3(0, 0, len1 * 0.5f);
            propR(R1, c1, Vec3(1.2f, 0.08f, len1), g);
            Mat3 R2 = Mat3::rotY(a) * Mat3::rotX(up + rng.range(0.7f, 1.1f));
            Vec3 tip = p + R1 * Vec3(0, 0, len1);
            propR(R2, tip + R2 * Vec3(0, 0, len2 * 0.5f), Vec3(0.85f, 0.07f, len2), g);
        }
        propR(Mat3::rotY(yaw), p + Vec3(0, -0.35f, 0), Vec3(0.75f, 0.55f, 0.75f), C(0.32f, 0.27f, 0.12f, MAT_STD));
        o.cols.push_back({base - Vec3(0.3f, 0, 0.3f), base + Vec3(0.3f, h, 0.3f), COL_SOLID | COL_PROP});
    }
    void tree(const Vec3& base, float h, const Vec3& leaf) {
        float yaw = rng.range(0, TAU);
        prop(base + Vec3(0, h * 0.3f, 0), Vec3(0.5f, h * 0.6f, 0.5f), yaw, C(0.45f, 0.36f, 0.27f, MAT_BARK));
        for (int i = 0; i < 3; i++) {
            float s = h * rng.range(0.35f, 0.55f);
            Vec3 off(rng.range(-0.8f, 0.8f), h * (0.6f + 0.15f * i), rng.range(-0.8f, 0.8f));
            prop(base + off, Vec3(s, s * 0.8f, s), rng.range(0, TAU), C(leaf.x * rng.range(0.85f, 1.1f), leaf.y * rng.range(0.85f, 1.1f), leaf.z, MAT_FOLIAGE));
        }
        o.cols.push_back({base - Vec3(0.3f, 0, 0.3f), base + Vec3(0.3f, h, 0.3f), COL_SOLID | COL_PROP});
    }
    void pine(const Vec3& base, float h) {
        prop(base + Vec3(0, h * 0.35f, 0), Vec3(0.45f, h * 0.7f, 0.45f), 0, C(0.42f, 0.32f, 0.24f, MAT_BARK));
        for (int i = 0; i < 3; i++) {
            float s = h * (0.45f - i * 0.11f);
            prop(base + Vec3(0, h * (0.35f + i * 0.2f), 0), Vec3(s, h * 0.25f, s), rng.range(0, TAU), C(0.10f, 0.30f + rng.f() * 0.06f, 0.14f, MAT_FOLIAGE));
        }
        o.cols.push_back({base - Vec3(0.3f, 0, 0.3f), base + Vec3(0.3f, h, 0.3f), COL_SOLID | COL_PROP});
    }
    // Photo-scanned model instance (origin at the model's bottom centre). Optional AABB collider.
    void mesh(int id, const Vec3& pos, float yaw, float scale, bool collide, const Vec3& tint = Vec3(1, 1, 1)) {
        MeshDraw d;
        d.mesh = id;
        d.xf = makeBox(pos, Vec3(scale, scale, scale), yaw, Vec4(tint.x, tint.y, tint.z, matCode(MAT_STD)));
        o.meshes.push_back(d);
        if (collide) {
            Vec3 s = meshNativeSize(id) * scale;
            float ca = std::fabs(std::cos(yaw)), sa = std::fabs(std::sin(yaw));
            Vec3 h(s.x * 0.5f * ca + s.z * 0.5f * sa, s.y * 0.5f, s.x * 0.5f * sa + s.z * 0.5f * ca);
            Vec3 c = pos + Vec3(0, h.y, 0);
            o.cols.push_back({c - h, c + h, (uint16_t)(COL_SOLID | COL_PROP)});
        }
    }
    void lampPost(const Vec3& base, float yawToRoad) {
        mesh(MESH_LAMP, base, yawToRoad + PI * 0.5f, 1.8f, false);
        o.cols.push_back({base - Vec3(0.2f, 0, 0.2f), base + Vec3(0.2f, 7.f, 0.2f), COL_SOLID | COL_PROP});
        o.lamps.push_back(base + Vec3(0, 6.4f, 0));
    }
    void neonStrip(const Vec3& c, const Vec3& s, const Vec3& col, bool light) {
        o.major.push_back(makeBox(c, s, 0, Vec4(col.x, col.y, col.z, matCode(MAT_EMISSIVE))));
        if (light) o.neons.push_back({c, 14.f, col * 0.35f});
    }
};

void genGround(Builder& b, int cx, int cz, const Vec3& col, int mat, bool sidewalk) {
    float x0 = cx * City::CELL, z0 = cz * City::CELL;
    Vec3 c(x0 + City::CELL * 0.5f, 0.075f, z0 + City::CELL * 0.5f);
    if (sidewalk) {
        b.majorBox(c, Vec3(City::CELL - 20.f, 0.17f, City::CELL - 20.f), 0, C(0.62f, 0.62f, 0.60f, MAT_SIDEWALK));
        b.majorBox(c + Vec3(0, 0.01f, 0), Vec3(City::CELL - 28.f, 0.17f, City::CELL - 28.f), 0, Vec4(col.x, col.y, col.z, matCode(mat)));
    } else {
        b.majorBox(c, Vec3(City::CELL - 20.f, 0.17f, City::CELL - 20.f), 0, Vec4(col.x, col.y, col.z, matCode(mat)));
    }
}

void genDowntown(Builder& b, float bx0, float bz0, float bs, float falloff, uint32_t h) {
    Rng& rng = b.rng;
    auto tower = [&](float cx, float cz, float w, float d, float ht) {
        Vec3 g = kGlass[rng.irange(0, 6)];
        float seed = rng.f();
        float podium = std::min(ht * 0.25f, 14.f);
        b.building(Vec3(cx, podium * 0.5f + 0.1f, cz), Vec3(w, podium, d), C(g.x * 0.9f, g.y * 0.9f, g.z * 0.9f, MAT_BUILDING, 0.3f));
        float tw = w * rng.range(0.7f, 0.9f), td = d * rng.range(0.7f, 0.9f);
        float mainH = ht - podium;
        int style = rng.irange(0, 2);
        if (style == 0) {
            b.building(Vec3(cx, podium + mainH * 0.5f, cz), Vec3(tw, mainH, td), C(g.x, g.y, g.z, MAT_BUILDING, 0.6f + seed * 0.39f));
        } else {
            float h1 = mainH * 0.65f;
            b.building(Vec3(cx, podium + h1 * 0.5f, cz), Vec3(tw, h1, td), C(g.x, g.y, g.z, MAT_BUILDING, 0.6f + seed * 0.39f));
            float h2 = mainH - h1;
            b.building(Vec3(cx, podium + h1 + h2 * 0.5f, cz), Vec3(tw * 0.7f, h2, td * 0.7f), C(g.x * 1.05f, g.y * 1.05f, g.z * 1.05f, MAT_BUILDING, 0.6f + seed * 0.3f));
            tw *= 0.7f; td *= 0.7f;
        }
        if (style == 2 || rng.chance(0.3f)) b.majorBox(Vec3(cx, ht + 9.f, cz), Vec3(0.6f, 18.f, 0.6f), 0, C(0.7f, 0.7f, 0.72f, MAT_METAL));
        if (rng.chance(0.55f)) {
            Vec3 n = kNeon[rng.irange(0, 5)];
            b.neonStrip(Vec3(cx, ht - 1.5f, cz), Vec3(tw + 0.4f, 0.5f, td + 0.4f), n * 0.8f, false);
        }
        for (int i = 0; i < 3; i++)
            b.prop(Vec3(cx + rng.range(-tw * 0.3f, tw * 0.3f), ht + 1.2f, cz + rng.range(-td * 0.3f, td * 0.3f)), Vec3(3, 2.4f, 2.5f), 0, C(0.55f, 0.56f, 0.58f, MAT_METAL));
        for (int i = -1; i <= 1; i += 2) {  // planters with ferns flanking the entrance
            Vec3 p(cx - w * 0.5f - 1.2f, City::LAND_Y, cz + i * 3.f);
            b.mesh(MESH_PLANTER, p, PI * 0.5f, 1.3f, true);
            b.mesh(MESH_FERN, p + Vec3(0, 0.5f, 0), rng.range(0, TAU), 0.55f, false);
        }
    };
    (void)h;
    if (rng.chance(0.35f)) {
        tower(bx0 + bs * 0.5f, bz0 + bs * 0.5f, bs * 0.75f, bs * 0.75f, 40.f + rng.f() * 180.f * falloff);
    } else {
        float hs = bs * 0.5f;
        for (int k = 0; k < 4; k++) {
            float cx = bx0 + hs * 0.5f + (k % 2) * hs, cz = bz0 + hs * 0.5f + (k / 2) * hs;
            if (rng.chance(0.15f)) {  // small plaza with trees
                b.tree(Vec3(cx, City::LAND_Y, cz), 6.f, Vec3(0.25f, 0.5f, 0.2f));
                continue;
            }
            tower(cx, cz, hs * 0.8f, hs * 0.8f, 25.f + rng.f() * 150.f * falloff);
        }
    }
}

void genOceanStrip(Builder& b, float bx0, float bz0, float bs, int cx, int cz) {
    Rng& rng = b.rng;
    (void)cx; (void)cz;
    // East row: art deco hotels facing the beach road.
    int n = 3;
    float seg = bs / n;
    for (int k = 0; k < n; k++) {
        float zc = bz0 + seg * (k + 0.5f);
        float depth = rng.range(22.f, 28.f), width = seg - rng.range(2.f, 4.f), ht = rng.range(11.f, 27.f);
        float xc = bx0 + bs - depth * 0.5f - 1.f;
        Vec3 col = kPastels[rng.irange(0, 7)];
        b.building(Vec3(xc, ht * 0.5f + 0.1f, zc), Vec3(depth, ht, width), C(col.x, col.y, col.z, MAT_BUILDING, rng.f() * 0.55f));
        // Deco fin on the roof and eyebrow ledges.
        b.majorBox(Vec3(xc + depth * 0.5f - 1.f, ht + 3.f, zc), Vec3(1.2f, 6.f, width * 0.25f), 0, C(col.x * 1.05f, col.y * 1.05f, col.z * 1.05f, MAT_STD));
        for (float y = 3.6f; y < ht - 1.f; y += 7.2f)
            b.prop(Vec3(xc + depth * 0.5f + 0.4f, y, zc), Vec3(0.8f, 0.25f, width), 0, C(0.97f, 0.97f, 0.95f, MAT_STD));
        Vec3 neon = kNeon[rng.irange(0, 5)];
        b.neonStrip(Vec3(xc + depth * 0.5f + 0.15f, std::min(ht - 1.5f, 8.f), zc), Vec3(0.3f, 0.35f, width * 0.9f), neon, true);
        b.neonStrip(Vec3(xc + depth * 0.5f + 0.15f, ht - 0.4f, zc), Vec3(0.3f, 0.3f, width), kNeon[rng.irange(0, 5)], false);
        if (rng.chance(0.7f)) {
            Vec3 sc = kNeon[rng.irange(0, 5)];
            b.neonStrip(Vec3(xc + depth * 0.5f + 0.6f, ht * 0.55f + 1.f, zc - width * 0.3f), Vec3(0.5f, std::min(9.f, ht * 0.45f), 1.4f), sc, true);
        }
        // Awning and cafe tables on the sidewalk.
        Vec3 aw = kPastels[rng.irange(0, 7)];
        b.prop(Vec3(bx0 + bs + 1.5f, 3.2f, zc), Vec3(3.2f, 0.25f, width * 0.6f), 0, C(aw.x * 0.9f, aw.y * 0.7f, aw.z * 0.7f, MAT_STD));
        if (rng.chance(0.6f))
            for (int t = -1; t <= 1; t += 2) b.mesh(MESH_CAFE_SET, Vec3(bx0 + bs + 1.4f, City::LAND_Y, zc + t * width * 0.18f), rng.range(-0.3f, 0.3f), 0.9f, true);
        b.mesh(MESH_PLANTER, Vec3(bx0 + bs - 0.2f, City::LAND_Y, zc - width * 0.42f), PI * 0.5f, 1.2f, true);
        b.mesh(MESH_FERN, Vec3(bx0 + bs - 0.2f, City::LAND_Y + 0.4f, zc - width * 0.42f), rng.range(0, TAU), 0.5f, false);
    }
    // West row: smaller shops/apartments.
    for (int k = 0; k < 3; k++) {
        float zc = bz0 + seg * (k + 0.5f);
        float depth = rng.range(16.f, 22.f), width = seg - 3.f, ht = rng.range(7.f, 16.f);
        float xc = bx0 + depth * 0.5f + 1.f;
        Vec3 col = kPastels[rng.irange(0, 7)];
        b.building(Vec3(xc, ht * 0.5f + 0.1f, zc), Vec3(depth, ht, width), C(col.x, col.y, col.z, MAT_BUILDING, rng.f() * 0.55f));
        if (rng.chance(0.6f)) b.neonStrip(Vec3(xc - depth * 0.5f - 0.15f, 4.f, zc), Vec3(0.3f, 0.3f, width * 0.8f), kNeon[rng.irange(0, 5)], true);
    }
    // Palms along the beach-facing sidewalk.
    for (float z = bz0 + 6.f; z < bz0 + bs; z += 13.f) b.palm(Vec3(bx0 + bs + 2.f, City::LAND_Y, z), rng.range(8.f, 12.f));
}

void genBeach(Builder& b, float bx0, float bz0, float bs, float coast) {
    Rng& rng = b.rng;
    float east = std::min(bx0 + bs + 14.f, coast);
    for (float z = bz0 + 4.f; z < bz0 + bs; z += 11.f) b.palm(Vec3(bx0 + 4.f, City::LAND_Y, z + rng.range(-2.f, 2.f)), rng.range(8.f, 13.f));
    int umbrellas = 6 + rng.irange(0, 5);
    for (int i = 0; i < umbrellas; i++) {
        float x = rng.range(bx0 + 8.f, std::max(bx0 + 10.f, east - 8.f)), z = rng.range(bz0, bz0 + bs);
        Vec3 col = kPastels[rng.irange(0, 7)];
        b.prop(Vec3(x, 1.3f, z), Vec3(0.08f, 2.4f, 0.08f), 0, C(0.9f, 0.9f, 0.9f, MAT_STD));
        b.prop(Vec3(x, 2.5f, z), Vec3(2.6f, 0.2f, 2.6f), rng.range(0, 1.5f), C(col.x, col.y * 0.8f, col.z * 0.8f, MAT_STD));
        b.prop(Vec3(x + 1.2f, 0.2f, z + 0.5f), Vec3(0.9f, 0.05f, 1.9f), 0, C(col.z, col.x, col.y, MAT_STD));
    }
    if (rng.chance(0.6f)) {  // lifeguard tower
        float x = std::max(bx0 + 10.f, east - 18.f), z = bz0 + bs * 0.5f;
        for (int i = 0; i < 4; i++) b.prop(Vec3(x + (i % 2 ? 1.2f : -1.2f), 1.5f, z + (i / 2 ? 1.2f : -1.2f)), Vec3(0.2f, 3.f, 0.2f), 0, C(0.9f, 0.9f, 0.85f, MAT_STD), true);
        b.prop(Vec3(x, 4.f, z), Vec3(3.f, 2.2f, 3.f), 0, C(0.95f, 0.5f, 0.6f, MAT_STD), true);
        b.prop(Vec3(x, 5.25f, z), Vec3(3.6f, 0.3f, 3.6f), 0, C(0.95f, 0.95f, 0.9f, MAT_STD));
    }
}

void genHouses(Builder& b, float bx0, float bz0, float bs, bool big, District d) {
    Rng& rng = b.rng;
    auto house = [&](float cx, float cz, float yawFront) {
        Vec3 col = kHouse[rng.irange(0, 6)];
        float w = big ? rng.range(14.f, 18.f) : rng.range(9.f, 12.f), dd = big ? rng.range(12.f, 15.f) : rng.range(8.f, 10.f);
        float ht = big ? rng.range(6.5f, 8.f) : rng.range(3.8f, 7.2f);
        bool rotated = std::fabs(std::sin(yawFront)) > 0.5f;
        Vec3 s = rotated ? Vec3(dd, ht, w) : Vec3(w, ht, dd);
        b.building(Vec3(cx, ht * 0.5f + 0.1f, cz), s, C(col.x, col.y, col.z, MAT_BUILDING, rng.f() * 0.5f));
        Vec3 roof = kPastels[rng.irange(0, 7)] * 0.55f;
        b.majorBox(Vec3(cx, ht + 0.25f, cz), s + Vec3(1.0f, 0.5f - s.y, 1.0f), 0, C(0.75f + roof.x * 0.3f, 0.45f + roof.y * 0.2f, 0.35f + roof.z * 0.2f, MAT_ROOF));
        // Driveway parking spot towards the street.
        Vec3 f = forwardFromYaw(yawFront);
        Vec3 r = rightFromYaw(yawFront);
        float off = (rotated ? s.x : s.z) * 0.5f + 3.5f;
        Vec3 pp = Vec3(cx, City::LAND_Y, cz) + f * off + r * ((rotated ? s.z : s.x) * 0.25f);
        b.o.parking.push_back({pp, yawFront + PI * (rng.chance(0.5f) ? 1.f : 0.f), d});
        b.prop(pp + Vec3(0, 0.02f, 0), Vec3(3.5f, 0.03f, 6.f), yawFront, C(0.55f, 0.55f, 0.55f, MAT_SIDEWALK));
        if (rng.chance(0.3f)) b.mesh(MESH_TRASHBAG, pp + r * 2.6f + f * 2.f, rng.range(0, TAU), 1.f, false);
        if (rng.chance(0.35f)) {
            Vec3 pc = Vec3(cx, 0.16f, cz) - f * (off + 1.5f);
            b.prop(pc, Vec3(5.f, 0.05f, 3.f), yawFront, Vec4(0.1f, 0.45f, 0.6f, matCode(MAT_WATER)));
            b.prop(pc - Vec3(0, 0.03f, 0), Vec3(6.f, 0.04f, 4.f), yawFront, C(0.9f, 0.9f, 0.88f, MAT_STD));
        }
    };
    float m = 12.f;
    if (big) {
        house(bx0 + bs * 0.28f, bz0 + m + 5.f, PI);
        house(bx0 + bs * 0.72f, bz0 + bs - m - 5.f, 0);
        house(bx0 + m + 6.f, bz0 + bs * 0.72f, -PI * 0.5f);
        house(bx0 + bs - m - 6.f, bz0 + bs * 0.30f, PI * 0.5f);
    } else {
        for (int k = 0; k < 3; k++) {
            float t = bs * (0.2f + 0.3f * k);
            house(bx0 + t, bz0 + m, PI);
            house(bx0 + bs - t, bz0 + bs - m, 0);
        }
        house(bx0 + m, bz0 + bs * 0.5f, -PI * 0.5f);
        house(bx0 + bs - m, bz0 + bs * 0.5f, PI * 0.5f);
    }
    int trees = big ? 6 : 4;
    for (int i = 0; i < trees; i++) {
        Vec3 p(bx0 + rng.range(bs * 0.3f, bs * 0.7f), City::LAND_Y, bz0 + rng.range(bs * 0.3f, bs * 0.7f));
        if (rng.chance(0.55f)) b.palm(p, rng.range(7.f, 11.f));
        else b.tree(p, rng.range(5.f, 8.f), Vec3(0.22f, 0.48f, 0.18f));
    }
}

void genPort(Builder& b, float bx0, float bz0, float bs, bool waterside) {
    Rng& rng = b.rng;
    if (waterside) {
        Vec3 cc = rng.chance(0.5f) ? Vec3(0.85f, 0.2f, 0.15f) : Vec3(0.2f, 0.4f, 0.75f);
        float x = bx0 + bs - 8.f, z = bz0 + bs * 0.5f;
        for (int i = 0; i < 4; i++) b.building(Vec3(x + (i % 2 ? 5.f : -5.f), 18.f, z + (i / 2 ? 7.f : -7.f)), Vec3(1.2f, 36.f, 1.2f), C(cc.x, cc.y, cc.z, MAT_METAL), false);
        b.majorBox(Vec3(x, 36.5f, z), Vec3(12.f, 2.f, 16.f), 0, C(cc.x, cc.y, cc.z, MAT_METAL));
        b.majorBox(Vec3(x + 18.f, 37.f, z), Vec3(48.f, 1.6f, 2.5f), 0, C(cc.x, cc.y, cc.z, MAT_METAL));
        b.majorBox(Vec3(x - 2.f, 39.f, z), Vec3(4.f, 3.f, 4.f), 0, C(0.9f, 0.9f, 0.9f, MAT_STD));
    }
    for (int k = 0; k < 6; k++) {
        Vec3 p(bx0 + rng.range(2.f, bs - 2.f), City::LAND_Y, bz0 + bs - rng.range(1.f, 4.f));
        b.mesh(rng.chance(0.75f) ? MESH_BARREL : MESH_TRASHBAG, p, rng.range(0, TAU), 1.f, true, rng.chance(0.5f) ? Vec3(1, 1, 1) : Vec3(0.6f, 0.75f, 1.f));
    }
    int rows = 4;
    for (int rr = 0; rr < rows; rr++)
        for (int k = 0; k < 6; k++) {
            if (rng.chance(0.25f)) continue;
            float x = bx0 + 8.f + rr * 13.f, z = bz0 + 8.f + k * 10.f;
            if (waterside && x > bx0 + bs - 18.f) continue;
            int stack = rng.irange(1, 3);
            for (int s = 0; s < stack; s++) {
                Vec3 cc = kContainer[rng.irange(0, 6)];
                b.building(Vec3(x, 1.3f + s * 2.6f + 0.1f, z), Vec3(12.f, 2.6f, 2.5f), C(cc.x, cc.y, cc.z, MAT_METAL));
            }
        }
}

void genIndustrial(Builder& b, float bx0, float bz0, float bs) {
    Rng& rng = b.rng;
    float w = rng.range(30.f, 45.f), d = rng.range(30.f, 50.f), ht = rng.range(8.f, 14.f);
    Vec3 c(bx0 + 4.f + w * 0.5f, ht * 0.5f + 0.1f, bz0 + 4.f + d * 0.5f);
    Vec3 col = rng.chance(0.5f) ? Vec3(0.75f, 0.72f, 0.65f) : Vec3(0.55f, 0.58f, 0.6f);
    b.building(c, Vec3(w, ht, d), C(col.x, col.y, col.z, MAT_METAL));
    for (int i = 0; i < 3; i++) b.majorBox(c + Vec3(0, ht * 0.5f + 0.6f, -d * 0.3f + i * d * 0.3f), Vec3(w, 1.2f, 2.f), 0, C(col.x * 0.8f, col.y * 0.8f, col.z * 0.8f, MAT_METAL));
    if (rng.chance(0.6f)) {
        float h = rng.range(20.f, 35.f);
        b.building(Vec3(bx0 + bs - 8.f, h * 0.5f, bz0 + 10.f), Vec3(3.f, h, 3.f), C(0.55f, 0.35f, 0.3f, MAT_STD), false);
        b.prop(Vec3(bx0 + bs - 8.f, h - 1.f, bz0 + 10.f), Vec3(3.3f, 1.f, 3.3f), 0, C(0.9f, 0.9f, 0.9f, MAT_STD));
    }
    for (int i = 0; i < 2; i++) b.building(Vec3(bx0 + bs - 10.f, 4.1f, bz0 + bs - 12.f - i * 11.f), Vec3(9.f, 8.f, 9.f), C(0.88f, 0.88f, 0.86f, MAT_METAL));
    for (int k = 0; k < 8; k++)
        b.mesh(MESH_BARREL, Vec3(bx0 + 4.f + (k % 4) * 0.7f, City::LAND_Y, bz0 + bs - 3.f - (k / 4) * 0.7f), rng.range(0, TAU), 1.f, true);
    b.mesh(MESH_TRASHCAN, Vec3(bx0 + 8.f, City::LAND_Y, bz0 + bs - 2.f), 0, 1.f, true);
}

void genSwamp(Builder& b, float bx0, float bz0, float bs, int detail) {
    Rng& rng = b.rng;
    int ponds = rng.irange(1, 2);
    for (int i = 0; i < ponds; i++) {
        float w = rng.range(18.f, 32.f), d = rng.range(18.f, 32.f);
        float x = rng.range(bx0 + w * 0.5f + 2.f, bx0 + bs - w * 0.5f - 2.f), z = rng.range(bz0 + d * 0.5f + 2.f, bz0 + bs - d * 0.5f - 2.f);
        b.majorBox(Vec3(x, 0.17f, z), Vec3(w, 0.04f, d), 0, Vec4(0.08f, 0.20f, 0.14f, matCode(MAT_WATER)));
        b.o.ponds.push_back({x - w * 0.5f, z - d * 0.5f, x + w * 0.5f, z + d * 0.5f});
    }
    int trees = 6 + detail * 3;
    for (int i = 0; i < trees; i++) {
        Vec3 p(rng.range(bx0, bx0 + bs), City::LAND_Y, rng.range(bz0, bz0 + bs));
        bool wet = false;
        for (auto& w : b.o.ponds) if (p.x > w.x0 - 1 && p.x < w.x1 + 1 && p.z > w.z0 - 1 && p.z < w.z1 + 1) wet = true;
        if (wet) continue;
        b.tree(p, rng.range(7.f, 12.f), Vec3(0.18f, 0.32f, 0.15f));
    }
    if (rng.chance(0.3f)) {
        Vec3 p(bx0 + bs * 0.5f, 0, bz0 + 10.f);
        for (int i = 0; i < 4; i++) b.prop(p + Vec3(i % 2 ? 3.f : -3.f, 0.8f, i / 2 ? 2.5f : -2.5f), Vec3(0.3f, 1.6f, 0.3f), 0, C(0.4f, 0.32f, 0.22f, MAT_STD), true);
        b.building(p + Vec3(0, 3.f, 0), Vec3(7.f, 2.8f, 6.f), C(0.55f, 0.45f, 0.32f, MAT_STD));
        b.majorBox(p + Vec3(0, 4.7f, 0), Vec3(8.f, 0.4f, 7.f), 0, C(0.35f, 0.30f, 0.28f, MAT_METAL));
    }
}

void genTown(Builder& b, float bx0, float bz0, float bs) {
    Rng& rng = b.rng;
    for (int k = 0; k < 4; k++) {
        float w = rng.range(12.f, 16.f), ht = rng.range(4.f, 7.f);
        float z = bz0 + 6.f + k * (bs - 12.f) / 3.f;
        Vec3 col = kPastels[rng.irange(0, 7)] * 0.92f;
        b.building(Vec3(bx0 + 10.f, ht * 0.5f + 0.1f, z), Vec3(16.f, ht, w), C(col.x, col.y, col.z, MAT_BUILDING, 0.2f));
        b.prop(Vec3(bx0 + 0.5f, 3.f, z), Vec3(2.5f, 0.2f, w * 0.8f), 0, C(0.7f, 0.2f, 0.2f, MAT_STD));
    }
    for (int i = 0; i < 6; i++) b.tree(Vec3(rng.range(bx0 + 25.f, bx0 + bs), City::LAND_Y, rng.range(bz0, bz0 + bs)), rng.range(6.f, 10.f), Vec3(0.2f, 0.4f, 0.16f));
}

void genIsland(Builder& b, float bx0, float bz0, float bs, bool westEdge) {
    Rng& rng = b.rng;
    for (int k = 0; k < 2; k++) {
        float x = bx0 + bs * (0.3f + 0.4f * k), z = bz0 + bs * rng.range(0.3f, 0.7f);
        float w = rng.range(16.f, 22.f), d = rng.range(12.f, 16.f);
        b.building(Vec3(x, 2.f, z), Vec3(w, 4.f, d), C(0.96f, 0.96f, 0.95f, MAT_STD));
        b.building(Vec3(x + 2.f, 6.f, z - 1.f), Vec3(w * 0.7f, 4.f, d * 0.8f), C(0.95f, 0.95f, 0.94f, MAT_BUILDING, 0.7f));
        b.majorBox(Vec3(x, 4.1f, z + d * 0.5f + 0.2f), Vec3(w * 0.9f, 3.6f, 0.2f), 0, C(0.5f, 0.6f, 0.65f, MAT_GLASS));
        b.prop(Vec3(x, 0.17f, z + d * 0.5f + 6.f), Vec3(10.f, 0.05f, 4.f), 0, Vec4(0.1f, 0.55f, 0.65f, matCode(MAT_WATER)));
    }
    for (int i = 0; i < 9; i++) b.palm(Vec3(rng.range(bx0, bx0 + bs), City::LAND_Y, rng.range(bz0, bz0 + bs)), rng.range(8.f, 13.f));
    (void)westEdge;
}

void genAirportCell(Builder& b, float bx0, float bz0, float bs, int cx, int cz) {
    Rng& rng = b.rng;
    if (cz == 2 && cx >= 2 && cx <= 6) {
        if (cx == 3) {  // terminal
            b.building(Vec3(bx0 + bs * 0.5f, 7.f, bz0 + bs * 0.6f), Vec3(bs * 0.95f, 14.f, 30.f), C(0.85f, 0.86f, 0.88f, MAT_BUILDING, 0.95f));
            b.majorBox(Vec3(bx0 + bs * 0.5f, 7.f, bz0 + bs * 0.6f - 15.2f), Vec3(bs * 0.9f, 11.f, 0.3f), 0, C(0.4f, 0.55f, 0.6f, MAT_GLASS));
        } else if (cx == 5) {  // control tower
            b.building(Vec3(bx0 + bs * 0.5f, 18.f, bz0 + bs * 0.5f), Vec3(5.f, 36.f, 5.f), C(0.88f, 0.88f, 0.86f, MAT_STD));
            b.building(Vec3(bx0 + bs * 0.5f, 38.f, bz0 + bs * 0.5f), Vec3(10.f, 5.f, 10.f), C(0.4f, 0.55f, 0.6f, MAT_GLASS));
        } else {
            b.building(Vec3(bx0 + bs * 0.5f, 9.f, bz0 + bs * 0.5f), Vec3(40.f, 18.f, 34.f), C(0.6f, 0.62f, 0.64f, MAT_METAL));
        }
    }
    if (cz == 4 && (cx == 2 || cx == 5)) {  // parked airliner prop
        Vec3 p(bx0 + bs * 0.5f, 0, bz0 + bs * 0.3f);
        b.building(p + Vec3(0, 3.5f, 0), Vec3(36.f, 4.f, 4.f), C(0.95f, 0.95f, 0.96f, MAT_PAINT));
        b.majorBox(p + Vec3(2.f, 2.8f, 0), Vec3(8.f, 0.5f, 34.f), 0, C(0.85f, 0.86f, 0.88f, MAT_METAL));
        b.majorBox(p + Vec3(-16.f, 7.f, 0), Vec3(5.f, 7.f, 0.5f), 0, C(0.1f, 0.4f, 0.75f, MAT_PAINT));
        b.majorBox(p + Vec3(-16.f, 4.f, 0), Vec3(3.f, 0.4f, 12.f), 0, C(0.85f, 0.86f, 0.88f, MAT_METAL));
        b.majorBox(p + Vec3(17.5f, 3.6f, 0), Vec3(2.f, 3.f, 3.f), 0, C(0.15f, 0.2f, 0.25f, MAT_GLASS));
    }
    for (int i = 0; i < 2; i++) b.prop(Vec3(rng.range(bx0, bx0 + bs), 0.5f, rng.range(bz0, bz0 + bs)), Vec3(0.4f, 1.f, 0.4f), 0, C(2.5f, 1.2f, 0.2f, MAT_EMISSIVE));
}

}  // namespace

// ---------------------------------------------------------------------------------------------
void City::generate(uint32_t seedIn, int detail, StaticWorld& col, int threads) {
    seed = seedIn;
    classify();
    buildRoads();
    col.reset(-600.f, -600.f, WORLD + 1600.f, WORLD + 600.f, 25.f);

    auto cellCenter = [&](int cx, int cz) { return Vec3((cx + 0.5f) * CELL, LAND_Y, (cz + 0.5f) * CELL); };
    auto pickCell = [&](District d, const Vec3& near, int skip) {
        std::vector<std::pair<float, int>> cand;
        for (int cz = 0; cz < G; cz++)
            for (int cx = 0; cx < G; cx++)
                if (district(cx, cz) == d && segmentExists(cx, cz, 2)) cand.push_back({distXZ(cellCenter(cx, cz), near), cz * G + cx});
        std::sort(cand.begin(), cand.end());
        if (cand.empty()) return std::make_pair(G / 2, G / 2);
        int k = cand[std::min<int>(skip, (int)cand.size() - 1)].second;
        return std::make_pair(k % G, k / G);
    };
    const auto pentCell = pickCell(District::Downtown, kDowntownCenter, 1);
    std::vector<CellOut> outs(G * G);
    auto work = [&](int t, int nt) {
        for (int cz = t; cz < G; cz += nt)
            for (int cx = 0; cx < G; cx++) {
                CellOut& o = outs[cz * G + cx];
                Rng rng(hash2i(cx, cz, seed) | 1u);
                Builder b{o, rng};
                District d = district(cx, cz);
                float x0 = cx * CELL, z0 = cz * CELL;
                float bx0 = x0 + 14.f, bz0 = z0 + 14.f, bs = CELL - 28.f;
                Vec3 cc(x0 + CELL * 0.5f, 0, z0 + CELL * 0.5f);
                if (d == District::Ocean) {
                    o.major.push_back(makeBox(Vec3(cc.x, WATER_Y - 0.05f, cc.z), Vec3(CELL, 0.1f, CELL), 0, Vec4(0.03f, 0.20f, 0.27f, matCode(MAT_WATER))));
                    o.major.push_back(makeBox(Vec3(cc.x, WATER_Y - 4.f, cc.z), Vec3(CELL, 0.2f, CELL), 0, C(0.55f, 0.5f, 0.4f, MAT_STD)));
                } else {
                    // Asphalt under the whole cell edge strip, then block content.
                    switch (d) {
                        case District::Beach: genGround(b, cx, cz, Vec3(0.93f, 0.85f, 0.66f), MAT_GROUND, false); break;
                        case District::Downtown: genGround(b, cx, cz, Vec3(0.68f, 0.67f, 0.64f), MAT_SIDEWALK, true); break;
                        case District::OceanStrip: genGround(b, cx, cz, Vec3(0.75f, 0.72f, 0.66f), MAT_SIDEWALK, true); break;
                        case District::Port: case District::Industrial: genGround(b, cx, cz, Vec3(0.45f, 0.45f, 0.44f), MAT_SIDEWALK, true); break;
                        case District::Airport: genGround(b, cx, cz, Vec3(0.40f, 0.55f, 0.30f), MAT_GROUND, false); break;
                        case District::Swamp: genGround(b, cx, cz, Vec3(0.30f, 0.38f, 0.20f), MAT_GROUND, false); break;
                        case District::Forest: genGround(b, cx, cz, Vec3(0.25f, 0.36f, 0.18f), MAT_GROUND, false); break;
                        default: genGround(b, cx, cz, Vec3(0.36f, 0.55f, 0.26f), MAT_GROUND, true); break;
                    }
                    // Fill road-edge strips that have no road (so there are no holes in the ground).
                    for (int side = 0; side < 4; side++) {
                        bool hasRoad = side == 0 ? segmentExists(cx, cz, 2) : side == 1 ? segmentExists(cx + 1, cz, 2)
                                     : side == 2 ? segmentExists(cx, cz, 0) : segmentExists(cx, cz + 1, 0);
                        if (hasRoad) continue;
                        Vec3 gc = (d == District::Beach) ? Vec3(0.93f, 0.85f, 0.66f) : (d == District::Swamp || d == District::Forest) ? Vec3(0.28f, 0.37f, 0.19f) : Vec3(0.36f, 0.55f, 0.26f);
                        if (d == District::Downtown || d == District::OceanStrip || d == District::Port || d == District::Industrial) gc = Vec3(0.62f, 0.62f, 0.6f);
                        Vec3 c, s;
                        if (side < 2) { c = Vec3(side == 0 ? x0 + 5.f : x0 + CELL - 5.f, 0.0f, cc.z); s = Vec3(10.f, 0.1f, CELL); }
                        else { c = Vec3(cc.x, 0.0f, side == 2 ? z0 + 5.f : z0 + CELL - 5.f); s = Vec3(CELL, 0.1f, 10.f); }
                        o.major.push_back(makeBox(c, s, 0, Vec4(gc.x, gc.y, gc.z, matCode(MAT_GROUND))));
                    }
                    switch (d) {
                        case District::Downtown: {
                            float fall = clampf(1.f - distXZ(cc, kDowntownCenter) / 420.f, 0.25f, 1.f);
                            if (!(cx == pentCell.first && cz == pentCell.second)) genDowntown(b, bx0, bz0, bs, fall, hash2i(cx, cz));
                        } break;
                        case District::OceanStrip: genOceanStrip(b, bx0, bz0, bs, cx, cz); break;
                        case District::Beach: genBeach(b, x0 + 10.f, z0, CELL, coastX(cc.z)); break;
                        case District::Residential: genHouses(b, bx0, bz0, bs, false, d); break;
                        case District::Suburb: genHouses(b, bx0, bz0, bs, true, d); break;
                        case District::Port: genPort(b, bx0, bz0, bs, !landCell(cx + 1, cz)); break;
                        case District::Industrial: genIndustrial(b, bx0, bz0, bs); break;
                        case District::Swamp: genSwamp(b, bx0, bz0, bs, detail); break;
                        case District::Forest:
                            for (int i = 0; i < 10 + detail * 6; i++) b.pine(Vec3(rng.range(x0 + 12.f, x0 + CELL - 12.f), LAND_Y, rng.range(z0 + 12.f, z0 + CELL - 12.f)), rng.range(10.f, 18.f));
                            break;
                        case District::Town: genTown(b, bx0, bz0, bs); break;
                        case District::Island: genIsland(b, bx0, bz0, bs, !landCell(cx - 1, cz)); break;
                        case District::Airport: genAirportCell(b, x0, z0, CELL, cx, cz); break;
                        default: break;
                    }
                }
                // Roads owned by this cell: segment +X from node (cx,cz) and +Z from node (cx,cz).
                auto addRoad = [&](int dir) {
                    if (!segmentExists(cx, cz, dir)) return;
                    bool bridge = dir == 0 && cz == BRIDGE_ROW && bridgeX_[nodeIndex(cx, cz)];
                    float y = bridge ? BRIDGE_Y : ROAD_Y;
                    Vec3 c = dir == 0 ? Vec3(x0 + CELL * 0.5f, y - 0.05f, z0) : Vec3(x0, y - 0.05f, z0 + CELL * 0.5f);
                    float yaw = dir == 0 ? PI * 0.5f : 0.f;
                    o.major.push_back(makeBox(c, Vec3(ROAD_HALF * 2.f, 0.1f, CELL - ROAD_HALF * 2.f), yaw, C(0.2f, 0.2f, 0.2f, MAT_ROAD)));
                    if (bridge) {
                        for (int s = -1; s <= 1; s += 2) {
                            Vec3 rc = c + Vec3(0, 0.6f, s * (ROAD_HALF - 0.3f));
                            o.major.push_back(makeBox(rc, Vec3(CELL, 0.9f, 0.4f), 0, C(0.85f, 0.85f, 0.82f, MAT_STD)));
                            o.cols.push_back({rc - Vec3(CELL * 0.5f, 0.45f, 0.2f), rc + Vec3(CELL * 0.5f, 0.45f, 0.2f), COL_SOLID});
                        }
                        for (int p = 0; p < 3; p++)
                            o.major.push_back(makeBox(Vec3(x0 + 15.f + p * 35.f, -1.5f, z0), Vec3(3.f, 4.f, 16.f), 0, C(0.7f, 0.7f, 0.68f, MAT_STD)));
                        o.lamps.push_back(c + Vec3(0, 7.f, ROAD_HALF - 1.f));
                        o.detail.push_back(makeBox(c + Vec3(0, 3.6f, ROAD_HALF - 0.6f), Vec3(0.2f, 7.f, 0.2f), 0, C(0.3f, 0.3f, 0.32f, MAT_METAL)));
                        return;
                    }
                    // Curbs on both sides and some street furniture on the sidewalk.
                    for (int sd = -1; sd <= 1; sd += 2) {
                        Vec3 across = dir == 0 ? Vec3(0, 0, (float)sd) : Vec3((float)sd, 0, 0);
                        Vec3 mid = dir == 0 ? Vec3(x0 + CELL * 0.5f, 0, z0) : Vec3(x0, 0, z0 + CELL * 0.5f);
                        Vec3 cpos = mid + across * (ROAD_HALF + 0.15f) + Vec3(0, 0.1f, 0);
                        if (isWater(cpos.x + across.x * 2.f, cpos.z + across.z * 2.f)) continue;
                        o.detail.push_back(makeBox(cpos, Vec3(0.3f, 0.2f, CELL - ROAD_HALF * 2.f), yaw, C(0.72f, 0.72f, 0.7f, MAT_STD)));
                        if (detail < 1) continue;
                        float along = rng.range(-30.f, 30.f);
                        Vec3 along3 = dir == 0 ? Vec3(along, 0, 0) : Vec3(0, 0, along);
                        Vec3 sw = mid + along3 + across * (ROAD_HALF + 2.6f) + Vec3(0, LAND_Y, 0);
                        float r = rng.f();
                        float faceRoad = yawFromDir(-across);
                        float alongYaw = dir == 0 ? 0.f : -PI * 0.5f;
                        if (r < 0.25f) {  // bench (photo-scanned)
                            b.mesh(MESH_BENCH, sw, alongYaw + (sd > 0 ? PI : 0.f), 0.8f, true);
                        } else if (r < 0.45f) {  // trash can
                            b.mesh(MESH_TRASHCAN, sw, alongYaw, 0.8f, true);
                            if (rng.chance(0.4f)) b.mesh(MESH_TRASHBAG, sw + across * 0.7f, rng.range(0, TAU), 1.f, false);
                        } else if (r < 0.6f) {  // hydrant at the curb
                            b.mesh(MESH_HYDRANT, sw + across * -1.4f, faceRoad, 1.f, true);
                        } else if (r < 0.68f) {  // bus stop shelter
                            b.prop(sw + Vec3(0, 2.5f, 0), Vec3(3.6f, 0.12f, 1.6f), faceRoad + PI * 0.5f, C(0.85f, 0.85f, 0.88f, MAT_METAL));
                            b.prop(sw + Vec3(0, 1.25f, 0) - across * 0.7f, Vec3(3.6f, 2.4f, 0.05f), faceRoad + PI * 0.5f, C(0.5f, 0.6f, 0.65f, MAT_GLASS));
                            b.prop(sw + Vec3(1.6f * (dir == 0 ? 1.f : 0.f), 1.3f, 1.6f * (dir == 0 ? 0.f : 1.f)), Vec3(0.12f, 2.5f, 0.12f), 0, C(0.3f, 0.3f, 0.32f, MAT_METAL));
                            b.prop(sw + Vec3(0, 1.3f, 0) - across * 0.66f, Vec3(1.2f, 1.6f, 0.06f), faceRoad + PI * 0.5f, C(0.9f, 0.85f, 0.7f, MAT_EMISSIVE));
                        }
                    }
                    // Street lamps on alternating sides.
                    for (int k = 0; k < 2; k++) {
                        float t = (k + 0.5f) / 2.f;
                        float side = k == 0 ? 1.f : -1.f;
                        Vec3 along = dir == 0 ? Vec3(x0 + ROAD_HALF + t * (CELL - 2 * ROAD_HALF), 0, z0) : Vec3(x0, 0, z0 + ROAD_HALF + t * (CELL - 2 * ROAD_HALF));
                        Vec3 across = dir == 0 ? Vec3(0, 0, side) : Vec3(side, 0, 0);
                        Vec3 base = along + across * (ROAD_HALF + 1.2f) + Vec3(0, LAND_Y, 0);
                        if (isWater(base.x, base.z)) continue;
                        b.lampPost(base, yawFromDir(-across));
                    }
                };
                addRoad(0);
                addRoad(2);
                // Intersection pad at node (cx,cz).
                const RoadNode& n = nodes[nodeIndex(cx, cz)];
                if (n.degree() > 0) {
                    o.major.push_back(makeBox(Vec3(x0, ROAD_Y - 0.05f, z0), Vec3(ROAD_HALF * 2.f, 0.1f, ROAD_HALF * 2.f), 0, C(0.2f, 0.2f, 0.2f, MAT_INTERSECTION)));
                    if (n.signal) {
                        for (int q = 0; q < 4; q++) {
                            Vec3 cp(x0 + (q % 2 ? 1.f : -1.f) * (ROAD_HALF + 0.8f), 0, z0 + (q / 2 ? 1.f : -1.f) * (ROAD_HALF + 0.8f));
                            o.detail.push_back(makeBox(cp + Vec3(0, 2.6f, 0), Vec3(0.25f, 5.2f, 0.25f), 0, C(0.18f, 0.2f, 0.2f, MAT_METAL)));
                            o.detail.push_back(makeBox(cp + Vec3(0, 4.6f, 0), Vec3(0.6f, 1.6f, 0.6f), 0, C(0.12f, 0.12f, 0.1f, MAT_STD)));
                        }
                    }
                }
            }
    };
    int nt = std::max(1, std::min(threads, 16));
    std::vector<std::thread> pool;
    for (int t = 0; t < nt; t++) pool.emplace_back(work, t, nt);
    for (auto& th : pool) th.join();

    // Merge cell outputs into chunks (major instances first for LOD).
    cellMeshes.assign(G * G, {});
    instances.clear(); chunks.clear(); lamps.clear(); neons.clear(); parking.clear(); ponds.clear(); pois.clear();
    for (int cz = 0; cz < G; cz++)
        for (int cx = 0; cx < G; cx++) {
            CellOut& o = outs[cz * G + cx];
            StaticChunk ch;
            ch.first = (int)instances.size();
            instances.insert(instances.end(), o.major.begin(), o.major.end());
            ch.majorCount = (int)o.major.size();
            instances.insert(instances.end(), o.detail.begin(), o.detail.end());
            ch.totalCount = ch.majorCount + (int)o.detail.size();
            ch.bmin = Vec3(cx * CELL - 30.f, -5.f, cz * CELL - 30.f);
            ch.bmax = Vec3((cx + 1) * CELL + 30.f, o.maxY + 20.f, (cz + 1) * CELL + 30.f);
            if (ch.totalCount) chunks.push_back(ch);
            for (const AABB& a : o.cols) col.add(a);
            cellMeshes[cz * G + cx] = o.meshes;
            lamps.insert(lamps.end(), o.lamps.begin(), o.lamps.end());
            neons.insert(neons.end(), o.neons.begin(), o.neons.end());
            parking.insert(parking.end(), o.parking.begin(), o.parking.end());
            ponds.insert(ponds.end(), o.ponds.begin(), o.ponds.end());
        }

    // Global geometry: open ocean beyond the map, mainland beyond the edges, the runway.
    auto addGlobal = [&](std::vector<BoxInstance> list) {
        StaticChunk ch;
        ch.first = (int)instances.size();
        instances.insert(instances.end(), list.begin(), list.end());
        ch.majorCount = ch.totalCount = (int)list.size();
        ch.bmin = Vec3(-3000, -10, -3000); ch.bmax = Vec3(WORLD + 3000, 60, WORLD + 3000);
        chunks.push_back(ch);
    };
    {
        std::vector<BoxInstance> g;
        Vec4 sea(0.03f, 0.20f, 0.27f, matCode(MAT_WATER));
        g.push_back(makeBox(Vec3(WORLD + 2500.f, WATER_Y - 0.05f, WORLD * 0.5f), Vec3(5000.f, 0.1f, WORLD + 6000.f), 0, sea));
        Vec4 land(0.24f, 0.36f, 0.18f, matCode(MAT_GROUND));
        g.push_back(makeBox(Vec3(-1500.f, 0.05f, WORLD * 0.5f), Vec3(3000.f, 0.1f, WORLD + 6000.f), 0, land));
        g.push_back(makeBox(Vec3(WORLD * 0.25f, 0.05f, -1500.f), Vec3(WORLD * 1.5f, 0.1f, 3000.f), 0, land));
        g.push_back(makeBox(Vec3(WORLD * 0.25f, 0.05f, WORLD + 1500.f), Vec3(WORLD * 1.5f, 0.1f, 3000.f), 0, land));
        // Runway (single box so the markings span its whole length).
        g.push_back(makeBox(Vec3(450.f, 0.12f, 350.f), Vec3(60.f, 0.1f, 620.f), PI * 0.5f, C(0.2f, 0.2f, 0.2f, MAT_RUNWAY)));
        // Distant hills ring for a horizon silhouette.
        Rng hr(seed ^ 0xABCD);
        for (int i = 0; i < 40; i++) {
            float x = -400.f - hr.range(0, 600.f), z = hr.range(-500.f, WORLD + 500.f);
            float h = hr.range(20.f, 70.f);
            g.push_back(makeBox(Vec3(x, h * 0.5f, z), Vec3(hr.range(150, 300), h, hr.range(150, 300)), hr.range(0, TAU), C(0.2f, 0.32f, 0.18f, MAT_FOLIAGE)));
        }
        addGlobal(g);
    }
    // World boundary walls (land sides) and a far-ocean limit.
    col.add({Vec3(-600, -10, -600), Vec3(-2, 200, WORLD + 600), COL_SOLID});
    col.add({Vec3(-600, -10, -600), Vec3(WORLD + 1600, 200, -2), COL_SOLID});
    col.add({Vec3(-600, -10, WORLD + 2), Vec3(WORLD + 1600, 200, WORLD + 600), COL_SOLID});
    col.add({Vec3(WORLD + 1200, -10, -600), Vec3(WORLD + 1600, 200, WORLD + 600), COL_SOLID});

    // ---- Points of interest ----
    auto addPOI = [&](POIType t, const std::string& name, District d, const Vec3& near, int skip) {
        auto c = pickCell(d, near, skip);
        POI p;
        p.type = t; p.name = name; p.cx = c.first; p.cz = c.second;
        // Marker on the west sidewalk, facing the road.
        p.pos = Vec3(c.first * CELL + ROAD_HALF + 2.5f, LAND_Y, (c.second + 0.5f) * CELL + (float)((int)t % 3 - 1) * 12.f);
        p.spawnPos = Vec3(c.first * CELL + 2.5f, ROAD_Y, p.pos.z);  // right-hand lane heading +Z... see Traffic
        p.spawnYaw = PI;
        pois.push_back(p);
        return p;
    };
    Vec3 stripMid(1800, 0, 1200);
    addPOI(POIType::Diner, "Sunrise Diner", District::OceanStrip, stripMid, 0);
    addPOI(POIType::Motel, "Seabreeze Motel", District::OceanStrip, stripMid, 1);
    addPOI(POIType::ClothingStore, "Threadline", District::OceanStrip, stripMid, 2);
    addPOI(POIType::Nightclub, "Club Pulse", District::OceanStrip, Vec3(1800, 0, 600), 0);
    addPOI(POIType::Restaurant, "Taco Tide", District::OceanStrip, Vec3(1800, 0, 1700), 0);
    addPOI(POIType::Garage, "Dex's Garage", District::Residential, Vec3(1100, 0, 1500), 3);
    addPOI(POIType::Hospital, "Solmar General", District::Residential, kDowntownCenter, 0);
    addPOI(POIType::PoliceStation, "SBPD Central", District::Downtown, kDowntownCenter, 4);
    addPOI(POIType::GunShop, "Coastline Sporting", District::Town, Vec3(350, 0, 1650), 0);
    addPOI(POIType::GasStation, "Sunfuel", District::Residential, Vec3(900, 0, 900), 0);
    addPOI(POIType::GasStation, "Sunfuel", District::Suburb, Vec3(600, 0, 2000), 0);
    addPOI(POIType::GasStation, "Sunfuel", District::Town, Vec3(350, 0, 1650), 1);

    // Penthouse: a dedicated tower in the downtown cell closest to the center.
    {
        auto c = pentCell;
        float tx = (c.first + 0.5f) * CELL, tz = (c.second + 0.5f) * CELL;
        // Remove the procedurally generated collision/instances of that cell is unnecessary: we
        // put the tower on top of a reserved footprint by adding it as an extra chunk instead.
        std::vector<BoxInstance> g;
        CellOut o; Rng rng(seed ^ 0x5151);
        Builder b{o, rng};
        float H = 132.f, S = 30.f;
        // Clear area: the tower stands in the block center; generated towers there are pushed
        // aside by design of pickCell (skip=1 picks a non-central cell, its towers may overlap; we
        // accept overlap visually as a podium cluster).
        b.building(Vec3(tx, H * 0.5f, tz), Vec3(S, H, S), C(0.30f, 0.42f, 0.55f, MAT_BUILDING, 0.95f));
        float fy = H;
        penthouse.floorY = fy;
        penthouse.center = Vec3(tx, fy, tz);
        penthouse.halfSize = S * 0.5f - 1.2f;
        b.majorBox(Vec3(tx, fy + 0.1f, tz), Vec3(S - 0.6f, 0.2f, S - 0.6f), 0, C(0.85f, 0.82f, 0.76f, MAT_SIDEWALK));
        b.majorBox(Vec3(tx, fy + 4.6f, tz), Vec3(S + 1.f, 0.6f, S + 1.f), 0, C(0.9f, 0.9f, 0.9f, MAT_STD));
        for (int i = 0; i < 4; i++) {  // corner pillars
            Vec3 p(tx + (i % 2 ? 1 : -1) * (S * 0.5f - 0.6f), fy + 2.3f, tz + (i / 2 ? 1 : -1) * (S * 0.5f - 0.6f));
            b.building(p, Vec3(1.f, 4.4f, 1.f), C(0.9f, 0.9f, 0.9f, MAT_STD));
        }
        for (int s = 0; s < 4; s++) {  // glass railings
            Vec3 rc = s < 2 ? Vec3(tx + (s ? 1 : -1) * (S * 0.5f - 0.4f), fy + 0.7f, tz) : Vec3(tx, fy + 0.7f, tz + (s == 3 ? 1 : -1) * (S * 0.5f - 0.4f));
            Vec3 rs = s < 2 ? Vec3(0.2f, 1.2f, S) : Vec3(S, 1.2f, 0.2f);
            b.building(rc, rs, C(0.6f, 0.75f, 0.8f, MAT_GLASS), false);
        }
        // Furniture: bed, sofa, coffee table, rug, TV, kitchen island, plants, piano.
        b.building(Vec3(tx - 8.f, fy + 0.5f, tz - 8.f), Vec3(4.f, 0.8f, 5.f), C(0.35f, 0.3f, 0.28f, MAT_STD));
        b.majorBox(Vec3(tx - 8.f, fy + 1.0f, tz - 8.5f), Vec3(3.8f, 0.3f, 3.6f), 0, C(0.92f, 0.9f, 0.86f, MAT_STD));
        b.mesh(MESH_SOFA, Vec3(tx + 1.5f, fy + 0.2f, tz + 2.f), PI, 1.f, true);
        b.mesh(MESH_SOFA, Vec3(tx + 4.5f, fy + 0.2f, tz + 2.f), PI, 1.f, true);
        b.majorBox(Vec3(tx + 3.f, fy + 0.25f, tz + 6.f), Vec3(7.f, 0.06f, 5.f), 0, C(0.65f, 0.1f, 0.12f, MAT_STD));
        b.mesh(MESH_COFFEE_TABLE, Vec3(tx + 3.f, fy + 0.2f, tz + 5.5f), 0, 1.f, true);
        b.mesh(MESH_PLANTER, Vec3(tx - 12.f, fy + 0.2f, tz + 12.f), 0, 1.3f, true);
        b.mesh(MESH_FERN, Vec3(tx - 12.f, fy + 0.6f, tz + 12.f), 0.7f, 0.6f, false);
        b.majorBox(Vec3(tx + 3.f, fy + 2.0f, tz + 11.f), Vec3(4.f, 2.2f, 0.15f), 0, C(0.3f, 1.2f, 1.8f, MAT_EMISSIVE));
        b.building(Vec3(tx - 7.f, fy + 0.55f, tz + 7.f), Vec3(5.f, 1.0f, 1.6f), C(0.95f, 0.95f, 0.95f, MAT_STD));
        b.building(Vec3(tx + 10.f, fy + 0.6f, tz - 9.f), Vec3(2.2f, 1.1f, 1.5f), C(0.05f, 0.05f, 0.06f, MAT_PAINT));
        for (int i = 0; i < 3; i++) b.tree(Vec3(tx - 12.f + i * 12.f, fy, tz - 12.f), 2.2f, Vec3(0.2f, 0.5f, 0.2f));
        b.majorBox(Vec3(tx + 12.f, fy + 3.0f, tz + 12.f), Vec3(0.6f, 0.4f, 0.6f), 0, C(3.f, 2.4f, 1.6f, MAT_EMISSIVE));
        o.neons.push_back({Vec3(tx, fy + 3.5f, tz), 26.f, Vec3(1.0f, 0.8f, 0.6f)});
        penthouse.bedPos = Vec3(tx - 8.f, fy + 0.2f, tz - 4.5f);
        penthouse.elevatorTop = Vec3(tx + 10.f, fy + 0.2f, tz);
        penthouse.elevatorBottom = Vec3(c.first * CELL + ROAD_HALF + 2.5f, LAND_Y, tz);
        // Elevator shaft cap.
        b.majorBox(Vec3(tx + 12.5f, fy + 2.3f, tz), Vec3(2.f, 4.4f, 3.f), 0, C(0.75f, 0.76f, 0.78f, MAT_METAL));
        StaticChunk ch;
        ch.first = (int)instances.size();
        instances.insert(instances.end(), o.major.begin(), o.major.end());
        instances.insert(instances.end(), o.detail.begin(), o.detail.end());
        ch.majorCount = ch.totalCount = (int)(o.major.size() + o.detail.size());
        ch.bmin = Vec3(tx - 30, -5, tz - 30); ch.bmax = Vec3(tx + 30, H + 30, tz + 30);
        chunks.push_back(ch);
        for (const AABB& a : o.cols) col.add(a);
        neons.insert(neons.end(), o.neons.begin(), o.neons.end());
        auto& pm = cellMeshes[c.second * G + c.first];
        pm.insert(pm.end(), o.meshes.begin(), o.meshes.end());
        POI p;
        p.type = POIType::Penthouse; p.name = "Bayview Tower Penthouse";
        p.cx = c.first; p.cz = c.second;
        p.pos = penthouse.elevatorBottom;
        p.spawnPos = Vec3(c.first * CELL + 2.5f, ROAD_Y, tz);
        pois.push_back(p);
    }
    // Helipad near the terminal and a marina on Keystone Isle.
    heliSpawn = Vec3(3 * CELL + 50.f, 0.2f, 1 * CELL + 50.f);
    {
        POI p; p.type = POIType::Helipad; p.name = "Solmar Heli Tours"; p.pos = heliSpawn + Vec3(10, 0, 0); p.spawnPos = heliSpawn; p.cx = 3; p.cz = 1;
        pois.push_back(p);
        std::vector<BoxInstance> g;
        g.push_back(makeBox(heliSpawn + Vec3(0, -0.1f, 0), Vec3(16, 0.15f, 16), 0, C(0.35f, 0.35f, 0.38f, MAT_SIDEWALK)));
        g.push_back(makeBox(heliSpawn + Vec3(0, 0.0f, 0), Vec3(1.2f, 0.06f, 7), 0, C(2.5f, 2.2f, 0.6f, MAT_EMISSIVE)));
        addGlobal(g);
    }
    {
        int ix = (int)(ISLAND_X0 / CELL);
        float z = (BRIDGE_ROW + 2) * CELL + 20.f;
        boatSpawn = Vec3(ISLAND_X0 - 25.f, WATER_Y, z);
        boatSpawnYaw = -PI * 0.5f;
        POI p; p.type = POIType::Marina; p.name = "Keystone Marina"; p.pos = Vec3(ISLAND_X0 + 4.f, LAND_Y, z); p.spawnPos = boatSpawn; p.spawnYaw = boatSpawnYaw;
        p.cx = ix; p.cz = (int)(z / CELL);
        pois.push_back(p);
        std::vector<BoxInstance> g;
        g.push_back(makeBox(Vec3(ISLAND_X0 - 12.f, 0.1f, z), Vec3(26.f, 0.3f, 4.f), 0, C(0.55f, 0.42f, 0.3f, MAT_STD)));
        for (int i = 0; i < 4; i++) g.push_back(makeBox(Vec3(ISLAND_X0 - 4.f - i * 7.f, -0.8f, z + 2.f), Vec3(0.4f, 2.f, 0.4f), 0, C(0.4f, 0.32f, 0.22f, MAT_STD)));
        addGlobal(g);
    }

    // Player start: on the sidewalk outside the Sunrise Diner.
    const POI* diner = findPOI(POIType::Diner);
    playerStart = diner ? diner->pos + Vec3(-1.0f, 0, -11.f) : Vec3(1500, LAND_Y, 1200);
    playerStartYaw = 0.f;
    std::printf("[world] Generated %d instances in %d chunks, %d colliders, %d lamps, %d POIs, %d parking spots\n",
                (int)instances.size(), (int)chunks.size(), col.count(), (int)lamps.size(), (int)pois.size(), (int)parking.size());
}

}  // namespace tw
