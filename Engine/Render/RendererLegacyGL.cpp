// Legacy renderer: OpenGL 1.1 fixed-function only (vertex arrays, GL lighting, GL fog).
// Target: Windows XP/Vista/7-era GPUs and software GL. No shaders, no FBOs, no VBOs.
// Lighting is per-vertex via GL_LIGHT0 (sun/moon); emissive geometry is drawn unlit.
#include "GLFuncs.h"
#include "Renderer.h"
#include "Font5x7.h"
#include "../../Platform/Platform.h"
#include <cstdio>
#include <algorithm>

namespace tw {

namespace {
struct LVert { float x, y, z, nx, ny, nz; uint8_t r, g, b, a; };

struct LegacyChunk {
    Vec3 bmin, bmax;
    std::vector<LVert> litMajor, litDetail, emissive;
};

const float kFaces[5][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0, 0, -1}};  // bottom face skipped

inline uint8_t toByte(float v) { return (uint8_t)clampf(v * 255.f, 0.f, 255.f); }

void appendBox(std::vector<LVert>& out, const BoxInstance& b, bool emissive) {
    int mat = (int)std::floor(b.col[3] + 0.0005f);
    float r = b.col[0], g = b.col[1], bl = b.col[2];
    if (emissive) { float m = std::max({r, g, bl, 1.f}); r /= m; g /= m; bl /= m; }
    if (mat == MAT_ROAD || mat == MAT_INTERSECTION || mat == MAT_RUNWAY) { r = g = bl = 0.16f; }
    if (mat == MAT_BUILDING) { r *= 0.85f; g *= 0.88f; bl *= 0.95f; }
    const float* rows[3] = {b.r0, b.r1, b.r2};
    auto xf = [&](float lx, float ly, float lz) {
        return Vec3(rows[0][0] * lx + rows[0][1] * ly + rows[0][2] * lz + rows[0][3],
                    rows[1][0] * lx + rows[1][1] * ly + rows[1][2] * lz + rows[1][3],
                    rows[2][0] * lx + rows[2][1] * ly + rows[2][2] * lz + rows[2][3]);
    };
    auto xn = [&](float lx, float ly, float lz) {
        return normalize(Vec3(rows[0][0] * lx + rows[0][1] * ly + rows[0][2] * lz, rows[1][0] * lx + rows[1][1] * ly + rows[1][2] * lz,
                              rows[2][0] * lx + rows[2][1] * ly + rows[2][2] * lz));
    };
    for (auto& f : kFaces) {
        Vec3 N(f[0], f[1], f[2]);
        Vec3 u = std::fabs(N.y) > 0.5f ? Vec3(1, 0, 0) : Vec3(0, 1, 0);
        Vec3 v = cross(N, u);
        Vec3 c = N * 0.5f;
        Vec3 p[4] = {c - u * 0.5f - v * 0.5f, c + u * 0.5f - v * 0.5f, c + u * 0.5f + v * 0.5f, c - u * 0.5f + v * 0.5f};
        if (dot(cross(p[1] - p[0], p[2] - p[0]), N) < 0) std::swap(p[1], p[3]);
        Vec3 wn = xn(N.x, N.y, N.z);
        int idx[6] = {0, 1, 2, 0, 2, 3};
        for (int i : idx) {
            Vec3 w = xf(p[i].x, p[i].y, p[i].z);
            out.push_back({w.x, w.y, w.z, wn.x, wn.y, wn.z, toByte(r), toByte(g), toByte(bl), 255});
        }
    }
}
}  // namespace

class RendererLegacyGL final : public Renderer {
public:
    bool init(Platform*) override {
        std::vector<uint8_t> atlas;
        buildFontAtlas(atlas);
        // GL_ALPHA textures exist since GL 1.0; expand to RGBA-free alpha.
        glGenTextures(1, &fontTex_);
        glBindTexture(GL_TEXTURE_2D, fontTex_);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, kFontAtlasW, kFontAtlasH, 0, GL_ALPHA, GL_UNSIGNED_BYTE, atlas.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        std::printf("[render] Legacy OpenGL 1.1 renderer: %s / %s\n", (const char*)glGetString(GL_RENDERER), (const char*)glGetString(GL_VERSION));
        return true;
    }
    void shutdown() override { glDeleteTextures(1, &fontTex_); }
    const char* name() const override { return "OpenGL 1.1 fixed-function (legacy)"; }

    void uploadStatic(const std::vector<BoxInstance>& inst, const std::vector<StaticChunk>& chunks) override {
        chunks_.clear();
        chunks_.resize(chunks.size());
        for (size_t ci = 0; ci < chunks.size(); ci++) {
            const StaticChunk& c = chunks[ci];
            LegacyChunk& lc = chunks_[ci];
            lc.bmin = c.bmin; lc.bmax = c.bmax;
            for (int i = 0; i < c.totalCount; i++) {
                const BoxInstance& b = inst[c.first + i];
                int mat = (int)std::floor(b.col[3] + 0.0005f);
                if (mat == MAT_EMISSIVE) appendBox(lc.emissive, b, true);
                else appendBox(i < c.majorCount ? lc.litMajor : lc.litDetail, b, false);
            }
        }
    }

    void renderScene(int width, int height, const FrameParams& fp, const std::vector<BoxInstance>& dynamic) override {
        stats = RenderStats();
        glViewport(0, 0, width, height);
        glClearColor(fp.fogColor.x, fp.fogColor.y, fp.fogColor.z, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Sky gradient (two quads, immediate mode).
        glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING); glDisable(GL_FOG); glDisable(GL_TEXTURE_2D);
        glMatrixMode(GL_PROJECTION); glLoadIdentity();
        glMatrixMode(GL_MODELVIEW); glLoadIdentity();
        glBegin(GL_QUADS);
        glColor3f(fp.skyHorizon.x, fp.skyHorizon.y, fp.skyHorizon.z); glVertex2f(-1, -1); glVertex2f(1, -1);
        glColor3f(fp.skyTop.x, fp.skyTop.y, fp.skyTop.z); glVertex2f(1, 1); glVertex2f(-1, 1);
        glEnd();

        glMatrixMode(GL_PROJECTION); glLoadMatrixf(fp.proj.m);
        glMatrixMode(GL_MODELVIEW); glLoadMatrixf(fp.view.m);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_CULL_FACE);
        glEnable(GL_FOG);
        glFogi(GL_FOG_MODE, GL_EXP);
        glFogf(GL_FOG_DENSITY, fp.fogDensity);
        float fogc[4] = {fp.fogColor.x, fp.fogColor.y, fp.fogColor.z, 1};
        glFogfv(GL_FOG_COLOR, fogc);

        glEnable(GL_LIGHTING);
        glEnable(GL_LIGHT0);
        glEnable(GL_COLOR_MATERIAL);
        glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
        glEnable(GL_NORMALIZE);
        float lpos[4] = {fp.sunDir.x, fp.sunDir.y, fp.sunDir.z, 0};
        glLightfv(GL_LIGHT0, GL_POSITION, lpos);
        float sun = fp.sunDir.y > 0 ? 1.f : 0.f;
        float diff[4] = {std::min(1.f, fp.sunColor.x * sun), std::min(1.f, fp.sunColor.y * sun), std::min(1.f, fp.sunColor.z * sun), 1};
        glLightfv(GL_LIGHT0, GL_DIFFUSE, diff);
        float amb[4] = {std::min(1.f, fp.ambSky.x + 0.05f), std::min(1.f, fp.ambSky.y + 0.05f), std::min(1.f, fp.ambSky.z + 0.05f), 1};
        glLightModelfv(GL_LIGHT_MODEL_AMBIENT, amb);
        float zero[4] = {0, 0, 0, 1};
        glLightfv(GL_LIGHT0, GL_AMBIENT, zero);

        glEnableClientState(GL_VERTEX_ARRAY);
        glEnableClientState(GL_NORMAL_ARRAY);
        glEnableClientState(GL_COLOR_ARRAY);
        Mat4 vp = fp.proj * fp.view;
        Frustum fr; fr.fromMatrix(vp);
        float legacyDraw = std::min(fp.drawDistance, 600.f);
        for (const LegacyChunk& c : chunks_) {
            float dx = std::max({c.bmin.x - fp.camPos.x, 0.f, fp.camPos.x - c.bmax.x});
            float dz = std::max({c.bmin.z - fp.camPos.z, 0.f, fp.camPos.z - c.bmax.z});
            float d = std::sqrt(dx * dx + dz * dz);
            if (d > legacyDraw || !fr.aabbVisible(c.bmin, c.bmax)) continue;
            drawArray(c.litMajor);
            if (d < fp.lodDistance) drawArray(c.litDetail);
            stats.chunksDrawn++;
        }
        dyn_.clear(); dynEmissive_.clear();
        for (const MeshDraw& md : fp.meshes) {  // no model support on GL 1.1: draw a proxy box
            BoxInstance b = md.xf;
            Vec3 sz = meshNativeSize(md.mesh);
            for (int r = 0; r < 3; r++) { float* row = r == 0 ? b.r0 : r == 1 ? b.r1 : b.r2; row[3] += row[1] * sz.y * 0.5f; row[0] *= sz.x; row[1] *= sz.y; row[2] *= sz.z; }
            b.col[0] *= 0.55f; b.col[1] *= 0.55f; b.col[2] *= 0.55f;
            appendBox(dyn_, b, false);
        }
        for (const BoxInstance& b : dynamic) {
            int mat = (int)std::floor(b.col[3] + 0.0005f);
            appendBox(mat == MAT_EMISSIVE ? dynEmissive_ : dyn_, b, mat == MAT_EMISSIVE);
        }
        drawArray(dyn_);

        glDisable(GL_LIGHTING);
        glDisableClientState(GL_NORMAL_ARRAY);
        for (const LegacyChunk& c : chunks_) {
            if (c.emissive.empty()) continue;
            float dx = std::max({c.bmin.x - fp.camPos.x, 0.f, fp.camPos.x - c.bmax.x});
            float dz = std::max({c.bmin.z - fp.camPos.z, 0.f, fp.camPos.z - c.bmax.z});
            if (std::sqrt(dx * dx + dz * dz) > legacyDraw || !fr.aabbVisible(c.bmin, c.bmax)) continue;
            drawArray(c.emissive, false);
        }
        drawArray(dynEmissive_, false);
        glDisableClientState(GL_VERTEX_ARRAY);
        glDisableClientState(GL_COLOR_ARRAY);
        glDisable(GL_FOG);
        glDisable(GL_CULL_FACE);
    }

    void render2D(int width, int height, const std::vector<Vert2D>& tris) override {
        if (tris.empty()) return;
        glViewport(0, 0, width, height);
        glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING); glDisable(GL_FOG); glDisable(GL_CULL_FACE);
        glMatrixMode(GL_PROJECTION); glLoadIdentity();
        glOrtho(0, width, height, 0, -1, 1);
        glMatrixMode(GL_MODELVIEW); glLoadIdentity();
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, fontTex_);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        glEnableClientState(GL_VERTEX_ARRAY);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glEnableClientState(GL_COLOR_ARRAY);
        glVertexPointer(2, GL_FLOAT, sizeof(Vert2D), &tris[0].x);
        glTexCoordPointer(2, GL_FLOAT, sizeof(Vert2D), &tris[0].u);
        glColorPointer(4, GL_FLOAT, sizeof(Vert2D), &tris[0].r);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)tris.size());
        glDisableClientState(GL_VERTEX_ARRAY);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        glDisableClientState(GL_COLOR_ARRAY);
        glDisable(GL_TEXTURE_2D);
        glDisable(GL_BLEND);
        stats.drawCalls++;
    }

    bool readPixels(int width, int height, std::vector<uint8_t>& rgb) override {
        rgb.resize((size_t)width * height * 3);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadBuffer(GL_BACK);
        glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
        return glGetError() == GL_NO_ERROR;
    }

private:
    void drawArray(const std::vector<LVert>& v, bool normals = true) {
        if (v.empty()) return;
        glVertexPointer(3, GL_FLOAT, sizeof(LVert), &v[0].x);
        if (normals) glNormalPointer(GL_FLOAT, sizeof(LVert), &v[0].nx);
        glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(LVert), &v[0].r);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)v.size());
        stats.drawCalls++;
        stats.instances += (int)v.size() / 30;
    }
    GLuint fontTex_ = 0;
    std::vector<LegacyChunk> chunks_;
    std::vector<LVert> dyn_, dynEmissive_;
};

Renderer* createRendererLegacyGL() { return new RendererLegacyGL(); }

}  // namespace tw
