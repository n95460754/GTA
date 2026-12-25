#include "Collision.h"
#include <algorithm>
#include <cfloat>

namespace tw {

void StaticWorld::reset(float minX, float minZ, float maxX, float maxZ, float cellSize) {
    minX_ = minX; minZ_ = minZ; cell_ = cellSize;
    nx_ = std::max(1, (int)std::ceil((maxX - minX) / cellSize));
    nz_ = std::max(1, (int)std::ceil((maxZ - minZ) / cellSize));
    boxes_.clear();
    grid_.assign((size_t)nx_ * nz_, {});
    stamp_.clear();
}

template <class F> void StaticWorld::forCells(float x0, float z0, float x1, float z1, F f) const {
    int i0 = std::max(0, (int)std::floor((x0 - minX_) / cell_)), i1 = std::min(nx_ - 1, (int)std::floor((x1 - minX_) / cell_));
    int j0 = std::max(0, (int)std::floor((z0 - minZ_) / cell_)), j1 = std::min(nz_ - 1, (int)std::floor((z1 - minZ_) / cell_));
    for (int j = j0; j <= j1; j++)
        for (int i = i0; i <= i1; i++) f(grid_[(size_t)j * nx_ + i]);
}

int StaticWorld::add(const AABB& b) {
    int id = (int)boxes_.size();
    boxes_.push_back(b);
    stamp_.push_back(0);
    int i0 = std::max(0, (int)std::floor((b.mn.x - minX_) / cell_)), i1 = std::min(nx_ - 1, (int)std::floor((b.mx.x - minX_) / cell_));
    int j0 = std::max(0, (int)std::floor((b.mn.z - minZ_) / cell_)), j1 = std::min(nz_ - 1, (int)std::floor((b.mx.z - minZ_) / cell_));
    for (int j = j0; j <= j1; j++)
        for (int i = i0; i <= i1; i++) grid_[(size_t)j * nx_ + i].push_back(id);
    return id;
}

bool circleRectPenetration(float cx, float cz, float r, float x0, float z0, float x1, float z1, float& px, float& pz) {
    float qx = clampf(cx, x0, x1), qz = clampf(cz, z0, z1);
    float dx = cx - qx, dz = cz - qz;
    float d2 = dx * dx + dz * dz;
    if (d2 > r * r) return false;
    if (d2 > 1e-8f) {
        float d = std::sqrt(d2);
        px = dx / d * (r - d); pz = dz / d * (r - d);
        return true;
    }
    // Center inside the rectangle: push out along the shallowest axis.
    float left = cx - x0, right = x1 - cx, back = cz - z0, front = z1 - cz;
    float m = std::min({left, right, back, front});
    px = pz = 0;
    if (m == left) px = -(left + r);
    else if (m == right) px = right + r;
    else if (m == back) pz = -(back + r);
    else pz = front + r;
    return true;
}

bool StaticWorld::pushCircle(Vec3& pos, float radius, float yMin, float yMax, Vec3* outNormal) const {
    bool hit = false;
    Vec3 acc(0, 0, 0);
    for (int iter = 0; iter < 3; iter++) {
        bool any = false;
        ++stampId_;
        forCells(pos.x - radius, pos.z - radius, pos.x + radius, pos.z + radius, [&](const std::vector<int>& ids) {
            for (int id : ids) {
                if (stamp_[id] == stampId_) continue;
                stamp_[id] = stampId_;
                const AABB& b = boxes_[id];
                if (!(b.flags & COL_SOLID)) continue;
                if (yMax < b.mn.y || yMin > b.mx.y) continue;
                float px, pz;
                if (circleRectPenetration(pos.x, pos.z, radius, b.mn.x, b.mn.z, b.mx.x, b.mx.z, px, pz)) {
                    pos.x += px; pos.z += pz;
                    acc.x += px; acc.z += pz;
                    any = hit = true;
                }
            }
        });
        if (!any) break;
    }
    if (outNormal) *outNormal = normalize(acc);
    return hit;
}

float StaticWorld::supportHeight(float x, float z, float radius, float maxY, float fallback) const {
    float best = fallback;
    ++stampId_;
    forCells(x - radius, z - radius, x + radius, z + radius, [&](const std::vector<int>& ids) {
        for (int id : ids) {
            if (stamp_[id] == stampId_) continue;
            stamp_[id] = stampId_;
            const AABB& b = boxes_[id];
            if (!(b.flags & COL_SOLID)) continue;
            if (x + radius * 0.5f < b.mn.x || x - radius * 0.5f > b.mx.x || z + radius * 0.5f < b.mn.z || z - radius * 0.5f > b.mx.z) continue;
            if (b.mx.y <= maxY && b.mx.y > best) best = b.mx.y;
        }
    });
    return best;
}

static bool rayAabb(const Vec3& o, const Vec3& invD, const AABB& b, float maxT, float& tOut, Vec3& n) {
    float tmin = 0, tmax = maxT;
    int axis = -1; float sign = 0;
    const float os[3] = {o.x, o.y, o.z}, id[3] = {invD.x, invD.y, invD.z};
    const float mn[3] = {b.mn.x, b.mn.y, b.mn.z}, mx[3] = {b.mx.x, b.mx.y, b.mx.z};
    for (int a = 0; a < 3; a++) {
        float t1 = (mn[a] - os[a]) * id[a], t2 = (mx[a] - os[a]) * id[a];
        float s = -1;
        if (t1 > t2) { std::swap(t1, t2); s = 1; }
        if (t1 > tmin) { tmin = t1; axis = a; sign = s; }
        tmax = std::min(tmax, t2);
        if (tmin > tmax) return false;
    }
    tOut = tmin;
    n = Vec3(0, 0, 0);
    if (axis == 0) n.x = sign; else if (axis == 1) n.y = sign; else if (axis == 2) n.z = sign;
    return true;
}

bool StaticWorld::raycast(const Vec3& o, const Vec3& dir, float maxT, RayHit& hit, uint16_t mask) const {
    Vec3 d = normalize(dir);
    Vec3 inv(d.x != 0 ? 1.f / d.x : 1e30f, d.y != 0 ? 1.f / d.y : 1e30f, d.z != 0 ? 1.f / d.z : 1e30f);
    float best = maxT;
    bool found = false;
    ++stampId_;
    // March along the ray in steps of one grid cell and test the boxes of the swept cells.
    float step = cell_ * 0.5f;
    for (float t = 0; t <= best + step; t += step) {
        Vec3 p = o + d * std::min(t, best);
        forCells(p.x - step, p.z - step, p.x + step, p.z + step, [&](const std::vector<int>& ids) {
            for (int id : ids) {
                if (stamp_[id] == stampId_) continue;
                stamp_[id] = stampId_;
                const AABB& b = boxes_[id];
                if (!(b.flags & mask)) continue;
                float th; Vec3 n;
                if (rayAabb(o, inv, b, best, th, n) && th < best) { best = th; hit.t = th; hit.normal = n; hit.boxIndex = id; found = true; }
            }
        });
        if (t > best) break;
    }
    return found;
}

bool StaticWorld::lineOfSight(const Vec3& a, const Vec3& b) const {
    Vec3 d = b - a;
    float len = length(d);
    if (len < 0.01f) return true;
    RayHit h;
    return !raycast(a, d, len - 0.2f, h, COL_BLOCKS_SIGHT);
}

}  // namespace tw
