// Rendering abstraction. The world is described as instanced oriented boxes with a
// material id; backends decide how to light them (GL 3.3 PBR-lite or GL 1.1 fixed path).
#pragma once
#include "../Core/Math.h"
#include "MeshIds.h"
#include <vector>
#include <cstdint>

namespace tw {

class Platform;

enum Material : int {
    MAT_STD = 0, MAT_BUILDING = 1, MAT_EMISSIVE = 2, MAT_PAINT = 3, MAT_GLASS = 4, MAT_FOLIAGE = 5,
    MAT_ROAD = 6, MAT_INTERSECTION = 7, MAT_WATER = 8, MAT_GROUND = 9, MAT_SIDEWALK = 10, MAT_SKIN = 11,
    MAT_RUNWAY = 12, MAT_METAL = 13, MAT_BARK = 14, MAT_ROOF = 15
};

// 3x4 affine transform rows + color (rgb, w = material + seed fraction).
struct BoxInstance {
    float r0[4], r1[4], r2[4];
    float col[4];
};
static_assert(sizeof(BoxInstance) == 64, "BoxInstance must be 64 bytes");

inline float matCode(int mat, float seed01 = 0.f) { return (float)mat + clampf(seed01, 0.f, 0.999f); }

inline BoxInstance makeBoxR(const Mat3& R, const Vec3& c, const Vec3& size, const Vec4& color) {
    BoxInstance b;
    float* rows[3] = {b.r0, b.r1, b.r2};
    float ct[3] = {c.x, c.y, c.z};
    for (int i = 0; i < 3; i++) {
        rows[i][0] = R.m[i][0] * size.x; rows[i][1] = R.m[i][1] * size.y; rows[i][2] = R.m[i][2] * size.z; rows[i][3] = ct[i];
    }
    b.col[0] = color.x; b.col[1] = color.y; b.col[2] = color.z; b.col[3] = color.w;
    return b;
}
inline BoxInstance makeBox(const Vec3& c, const Vec3& size, float yaw, const Vec4& color) {
    return makeBoxR(Mat3::rotY(yaw), c, size, color);
}
inline Vec3 boxCenter(const BoxInstance& b) { return {b.r0[3], b.r1[3], b.r2[3]}; }

// Groups of static instances (one per city cell). Major instances (buildings, roads) come
// first so distant chunks can draw a reduced LOD by only drawing [first, first+majorCount).
struct StaticChunk {
    Vec3 bmin, bmax;
    int first = 0, majorCount = 0, totalCount = 0;
};

struct PointLight { Vec3 pos; float radius; Vec3 color; };

// One placed instance of a photo-scanned model: xf.rows = rotation * uniform scale, origin at the
// model's bottom centre; xf.col.rgb tints the texture.
struct MeshDraw { int mesh; BoxInstance xf; };

struct FrameParams {
    Mat4 view, proj;
    Vec3 camPos;
    Vec3 sunDir{0, 1, 0}, sunColor{1, 1, 1};
    Vec3 ambSky{0.3f, 0.35f, 0.4f}, ambGround{0.15f, 0.13f, 0.1f};
    Vec3 skyTop{0.2f, 0.4f, 0.8f}, skyHorizon{0.7f, 0.8f, 0.9f};
    Vec3 fogColor{0.7f, 0.8f, 0.9f};
    float fogDensity = 0.0012f;
    float night = 0, wet = 0, time = 0, cloudCover = 0.3f, lightning = 0, wind = 1;
    Vec3 moonDir{0, 1, 0};
    bool spotOn = false;
    Vec3 spotPos, spotDir{0, -1, 0}, spotColor;
    float spotCos = 0.95f;
    std::vector<PointLight> lights;
    float drawDistance = 900, lodDistance = 350;
    bool shadows = true;
    int shadowRes = 2048;
    bool bloom = true;
    float renderScale = 1.f;
    float exposure = 1.f;
    float saturation = 1.f;
    bool textures = true;   // photo-scanned PBR texture layers (if found on disk)
    bool ssao = true;       // screen-space ambient occlusion
    std::vector<MeshDraw> meshes;  // visible model instances this frame
    float meshDistance = 110.f;
    bool ssr = true;          // screen-space reflections on wet roads and water
    float motionBlur = 0.f;   // 0 = off, 1 = full camera motion blur
    float dofFocus = 0.f;     // >0: depth of field focused at this distance (cinematic camera)
};

struct Vert2D { float x, y, u, v; float r, g, b, a; };

struct RenderStats { int drawCalls = 0; int instances = 0; int chunksDrawn = 0; float gpuMs = 0; };

class Renderer {
public:
    virtual ~Renderer() = default;
    virtual bool init(Platform* platform) = 0;
    virtual void shutdown() = 0;
    virtual const char* name() const = 0;
    virtual void uploadStatic(const std::vector<BoxInstance>& inst, const std::vector<StaticChunk>& chunks) = 0;
    virtual void renderScene(int width, int height, const FrameParams& fp, const std::vector<BoxInstance>& dynamic) = 0;
    virtual void render2D(int width, int height, const std::vector<Vert2D>& tris) = 0;
    virtual bool readPixels(int width, int height, std::vector<uint8_t>& rgb) = 0;
    RenderStats stats;
};

Renderer* createRendererGL33();
Renderer* createRendererLegacyGL();

}  // namespace tw
