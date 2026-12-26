// Static collision world: axis-aligned boxes in a uniform spatial hash grid.
// Used by characters, vehicles, line-of-sight checks (witnesses/police) and bullets.
#pragma once
#include "../Engine/Core/Math.h"
#include <vector>
#include <cstdint>

namespace tw {

struct AABB {
    Vec3 mn, mx;
    uint16_t flags = 0;  // COL_* bits
};

enum : uint16_t { COL_SOLID = 1, COL_BLOCKS_SIGHT = 2, COL_PROP = 4 };

struct RayHit {
    float t = 0;
    Vec3 normal;
    int boxIndex = -1;
};

class StaticWorld {
public:
    void reset(float minX, float minZ, float maxX, float maxZ, float cellSize = 25.f);
    int add(const AABB& box);
    const AABB& box(int i) const { return boxes_[i]; }
    int count() const { return (int)boxes_.size(); }

    // Push a vertical capsule-ish circle (radius, vertical span) out of all overlapping boxes.
    // Returns true on contact; outNormal accumulates the push direction (XZ).
    bool pushCircle(Vec3& pos, float radius, float yMin, float yMax, Vec3* outNormal = nullptr) const;
    // Highest solid top surface under (x,z) that is at or below maxY (for standing on roofs/props).
    float supportHeight(float x, float z, float radius, float maxY, float fallback) const;
    bool raycast(const Vec3& origin, const Vec3& dir, float maxT, RayHit& hit, uint16_t mask = COL_SOLID) const;
    bool lineOfSight(const Vec3& a, const Vec3& b) const;

private:
    template <class F> void forCells(float x0, float z0, float x1, float z1, F f) const;
    float minX_ = 0, minZ_ = 0, cell_ = 25;
    int nx_ = 1, nz_ = 1;
    std::vector<AABB> boxes_;
    std::vector<std::vector<int>> grid_;
    mutable std::vector<uint32_t> stamp_;
    mutable uint32_t stampId_ = 0;
};

// Circle-vs-rect helper in XZ: returns penetration vector to move the circle out (zero if none).
bool circleRectPenetration(float cx, float cz, float r, float x0, float z0, float x1, float z1, float& px, float& pz);

}  // namespace tw
