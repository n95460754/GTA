// Modern renderer: OpenGL 3.3 core. Instanced boxes, cascaded-style single shadow map that
// follows the camera, HDR target with bloom, ACES tonemapping, dynamic resolution.
#include "GLFuncs.h"
#include "Renderer.h"
#include "ShadersGL33.h"
#include "Font5x7.h"
#include "../../Platform/Platform.h"
#include "../ThirdParty/stb_image.h"
#include <fstream>
#include <cstdio>
#include <cstring>
#include <string>
#include <algorithm>

namespace tw {

// True when running on an OpenGL ES 3 context (Android, or desktop with --gles). The same GLSL 3.30
// sources are used; only the header is swapped, so both paths stay in sync.
static bool gGLES = false;

static GLuint compileShader(GLenum type, const char* srcIn) {
    std::string code = srcIn;
    if (gGLES) {
        size_t p = code.find("#version 330 core");
        if (p != std::string::npos)
            code.replace(p, 17, "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n"
                                "precision highp sampler2DArray;\nprecision highp sampler2DShadow;");
    }
    const char* src = code.c_str();
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        std::fprintf(stderr, "Shader compile error:\n%s\n", log);
    }
    return s;
}

static GLuint linkProgram(const char* vs, const char* fs) {
    GLuint v = compileShader(GL_VERTEX_SHADER, vs), f = compileShader(GL_FRAGMENT_SHADER, fs);
    GLuint p = glCreateProgram();
    glAttachShader(p, v); glAttachShader(p, f);
    glLinkProgram(p);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetProgramInfoLog(p, sizeof(log), nullptr, log);
        std::fprintf(stderr, "Program link error:\n%s\n", log);
        return 0;
    }
    glDeleteShader(v); glDeleteShader(f);
    return p;
}

struct RenderTarget {
    GLuint fbo = 0, color = 0, depth = 0, color2 = 0;
    int w = 0, h = 0;
};

class RendererGL33 final : public Renderer {
public:
    bool init(Platform* platform) override {
        if (!loadGLFunctions(platform)) return false;
        gGLES = platform->actualApi() == GraphicsApi::GLES3;
        progBox_ = linkProgram(shaders::kBoxVS, shaders::kBoxFS);
        progShadow_ = linkProgram(shaders::kShadowVS, shaders::kShadowFS);
        progSky_ = linkProgram(shaders::kFullscreenVS, shaders::kSkyFS);
        progBright_ = linkProgram(shaders::kFullscreenVS, shaders::kBrightFS);
        progBlur_ = linkProgram(shaders::kFullscreenVS, shaders::kBlurFS);
        progComposite_ = linkProgram(shaders::kFullscreenVS, shaders::kCompositeFS);
        progSsao_ = linkProgram(shaders::kFullscreenVS, shaders::kSsaoFS);
        prog2D_ = linkProgram(shaders::k2DVS, shaders::k2DFS);
        if (!progBox_ || !progShadow_ || !progSky_ || !progBright_ || !progBlur_ || !progComposite_ || !prog2D_ || !progSsao_) return false;

        // Unit cube: 36 vertices, position + normal.
        static const float faces[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        std::vector<float> cube;
        for (auto& n : faces) {
            Vec3 N(n[0], n[1], n[2]);
            Vec3 u = std::fabs(N.y) > 0.5f ? Vec3(1, 0, 0) : Vec3(0, 1, 0);
            Vec3 v = cross(N, u);
            Vec3 c = N * 0.5f;
            Vec3 p[4] = {c - u * 0.5f - v * 0.5f, c + u * 0.5f - v * 0.5f, c + u * 0.5f + v * 0.5f, c - u * 0.5f + v * 0.5f};
            // Ensure CCW winding when seen from outside.
            if (dot(cross(p[1] - p[0], p[2] - p[0]), N) < 0) std::swap(p[1], p[3]);
            int idx[6] = {0, 1, 2, 0, 2, 3};
            for (int i : idx) { cube.insert(cube.end(), {p[i].x, p[i].y, p[i].z, N.x, N.y, N.z}); }
        }
        glGenVertexArrays(1, &vao_);
        glBindVertexArray(vao_);
        glGenBuffers(1, &cubeVbo_);
        glBindBuffer(GL_ARRAY_BUFFER, cubeVbo_);
        glBufferData(GL_ARRAY_BUFFER, cube.size() * sizeof(float), cube.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 24, (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 24, (void*)12);
        for (int i = 2; i <= 5; i++) { glEnableVertexAttribArray(i); glVertexAttribDivisor(i, 1); }
        glGenBuffers(1, &staticVbo_);
        glGenBuffers(1, &dynVbo_);
        glBindVertexArray(0);

        glGenVertexArrays(1, &emptyVao_);

        glGenVertexArrays(1, &vao2D_);
        glBindVertexArray(vao2D_);
        glGenBuffers(1, &vbo2D_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo2D_);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vert2D), (void*)0);
        glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vert2D), (void*)8);
        glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(Vert2D), (void*)16);
        glBindVertexArray(0);

        std::vector<uint8_t> atlas;
        buildFontAtlas(atlas);
        glGenTextures(1, &fontTex_);
        glBindTexture(GL_TEXTURE_2D, fontTex_);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, kFontAtlasW, kFontAtlasH, 0, GL_RED, GL_UNSIGNED_BYTE, atlas.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        cacheUniforms();
        loadTextureLayers(platform);
        loadMeshes(platform);
        std::printf("[render] OpenGL 3.3 renderer: %s / %s\n", (const char*)glGetString(GL_RENDERER), (const char*)glGetString(GL_VERSION));
        return true;
    }

    void shutdown() override {
        destroyTarget(hdr_); destroyTarget(bloomA_); destroyTarget(bloomB_); destroyTarget(ssao_);
        GLuint arr[3] = {albedoArr_, normalArr_, roughArr_};
        glDeleteTextures(3, arr);
        if (shadowFbo_) glDeleteFramebuffers(1, &shadowFbo_);
        if (shadowTex_) glDeleteTextures(1, &shadowTex_);
        GLuint bufs[] = {cubeVbo_, staticVbo_, dynVbo_, vbo2D_};
        glDeleteBuffers(4, bufs);
        GLuint vaos[] = {vao_, emptyVao_, vao2D_};
        glDeleteVertexArrays(3, vaos);
        glDeleteTextures(1, &fontTex_);
        for (GLuint p : {progBox_, progShadow_, progSky_, progBright_, progBlur_, progComposite_, prog2D_}) glDeleteProgram(p);
    }

    const char* name() const override { return gGLES ? "OpenGL ES 3 (HDR, shadows, bloom)" : "OpenGL 3.3 Core (HDR, shadows, bloom)"; }

    void uploadStatic(const std::vector<BoxInstance>& inst, const std::vector<StaticChunk>& chunks) override {
        chunks_ = chunks;
        glBindBuffer(GL_ARRAY_BUFFER, staticVbo_);
        glBufferData(GL_ARRAY_BUFFER, inst.size() * sizeof(BoxInstance), inst.data(), GL_STATIC_DRAW);
        staticCount_ = (int)inst.size();
    }

    void renderScene(int width, int height, const FrameParams& fp, const std::vector<BoxInstance>& dynamic) override {
        stats = RenderStats();
        int sw = std::max(64, (int)(width * fp.renderScale)), sh = std::max(64, (int)(height * fp.renderScale));
        ensureTarget(hdr_, sw, sh, true);
        int bw = std::max(16, sw / 2), bh = std::max(16, sh / 2);
        if (fp.bloom) { ensureTarget(bloomA_, bw, bh, false); ensureTarget(bloomB_, bw, bh, false); }

        // Upload dynamic instances (orphan + refill).
        glBindBuffer(GL_ARRAY_BUFFER, dynVbo_);
        glBufferData(GL_ARRAY_BUFFER, std::max<size_t>(1, dynamic.size()) * sizeof(BoxInstance), nullptr, GL_STREAM_DRAW);
        if (!dynamic.empty()) glBufferSubData(GL_ARRAY_BUFFER, 0, dynamic.size() * sizeof(BoxInstance), dynamic.data());

        Mat4 viewProj = fp.proj * fp.view;
        Frustum fr; fr.fromMatrix(viewProj);

        // ---- Shadow pass ----
        bool shadows = fp.shadows && fp.sunDir.y > 0.06f;
        Mat4 shadowVP;
        if (shadows) {
            ensureShadow(fp.shadowRes);
            float radius = 170.f;
            Vec3 fwd = normalize(Vec3(-fp.view.at(2, 0), 0, -fp.view.at(2, 2)));
            Vec3 center = fp.camPos + fwd * (radius * 0.55f);
            center.y = 0;
            float texel = radius * 2.f / (float)shadowRes_;
            Vec3 up = std::fabs(fp.sunDir.y) > 0.98f ? Vec3(0, 0, 1) : Vec3(0, 1, 0);
            Mat4 lv = Mat4::lookAt(center + fp.sunDir * 600.f, center, up);
            // Snap to texel grid in light space to avoid shimmering.
            Vec4 o = lv * Vec4(0, 0, 0, 1);
            float sx = std::fmod(o.x, texel), sy = std::fmod(o.y, texel);
            Mat4 snap; snap.at(0, 3) = -sx; snap.at(1, 3) = -sy;
            Mat4 lp = Mat4::ortho(-radius, radius, -radius, radius, 1.f, 1400.f);
            shadowVP = lp * snap * lv;
            Frustum sfr; sfr.fromMatrix(shadowVP);
            glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
            glViewport(0, 0, shadowRes_, shadowRes_);
            glClear(GL_DEPTH_BUFFER_BIT);
            glEnable(GL_DEPTH_TEST);
            glEnable(GL_CULL_FACE);
            glCullFace(GL_BACK);
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(2.0f, 4.0f);
            glUseProgram(progShadow_);
            glUniformMatrix4fv(uShadowVPS_, 1, GL_FALSE, shadowVP.m);
            glBindVertexArray(vao_);
            for (const StaticChunk& c : chunks_) {
                if (!sfr.aabbVisible(c.bmin, c.bmax)) continue;
                float d = distToChunk(fp.camPos, c);
                if (d > radius * 2.2f) continue;
                drawRange(staticVbo_, c.first, c.majorCount + (d < 260.f ? (c.totalCount - c.majorCount) : 0));
            }
            drawRange(dynVbo_, 0, (int)dynamic.size());
            uploadMeshInstances(fp);
            drawMeshes(false);
            glBindVertexArray(vao_);
            glDisable(GL_POLYGON_OFFSET_FILL);
        }

        // ---- Main pass into HDR target ----
        glBindFramebuffer(GL_FRAMEBUFFER, hdr_.fbo);
        glViewport(0, 0, sw, sh);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDepthMask(GL_FALSE);
        glUseProgram(progSky_);
        Mat4 inv = viewProj.inverse();
        glUniformMatrix4fv(uSky_.invVP, 1, GL_FALSE, inv.m);
        glUniform3f(uSky_.sunDir, fp.sunDir.x, fp.sunDir.y, fp.sunDir.z);
        glUniform3f(uSky_.sunColor, fp.sunColor.x, fp.sunColor.y, fp.sunColor.z);
        glUniform3f(uSky_.skyTop, fp.skyTop.x, fp.skyTop.y, fp.skyTop.z);
        glUniform3f(uSky_.skyHorizon, fp.skyHorizon.x, fp.skyHorizon.y, fp.skyHorizon.z);
        glUniform3f(uSky_.moonDir, fp.moonDir.x, fp.moonDir.y, fp.moonDir.z);
        glUniform3f(uSky_.fog, fp.fogColor.x, fp.fogColor.y, fp.fogColor.z);
        glUniform1f(uSky_.time, fp.time);
        glUniform1f(uSky_.night, fp.night);
        glUniform1f(uSky_.cloud, fp.cloudCover);
        glUniform1f(uSky_.lightning, fp.lightning);
        glBindVertexArray(emptyVao_);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        stats.drawCalls++;

        glDepthMask(GL_TRUE);
        glClear(GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glUseProgram(progBox_);
        setBoxUniforms(fp, viewProj, shadows, shadowVP);
        glBindVertexArray(vao_);
        for (const StaticChunk& c : chunks_) {
            float d = distToChunk(fp.camPos, c);
            if (d > fp.drawDistance) continue;
            if (!fr.aabbVisible(c.bmin, c.bmax)) continue;
            int count = d > fp.lodDistance ? c.majorCount : c.totalCount;
            drawRange(staticVbo_, c.first, count);
            stats.chunksDrawn++;
        }
        drawRange(dynVbo_, 0, (int)dynamic.size());
        if (!shadows) uploadMeshInstances(fp);
        drawMeshes(true);

        // ---- Post ----
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glBindVertexArray(emptyVao_);
        if (fp.ssao) {
            ensureTarget(ssao_, bw, bh, false);
            glBindFramebuffer(GL_FRAMEBUFFER, ssao_.fbo);
            glViewport(0, 0, bw, bh);
            glUseProgram(progSsao_);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, hdr_.depth);
            glUniform1i(glGetUniformLocation(progSsao_, "uDepth"), 0);
            Mat4 invP = fp.proj.inverse();
            glUniformMatrix4fv(glGetUniformLocation(progSsao_, "uProj"), 1, GL_FALSE, fp.proj.m);
            glUniformMatrix4fv(glGetUniformLocation(progSsao_, "uInvProj"), 1, GL_FALSE, invP.m);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            stats.drawCalls++;
        }
        if (fp.bloom) {
            glBindFramebuffer(GL_FRAMEBUFFER, bloomA_.fbo);
            glViewport(0, 0, bw, bh);
            glUseProgram(progBright_);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, hdr_.color);
            glUniform1i(glGetUniformLocation(progBright_, "uTex"), 0);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            glUseProgram(progBlur_);
            glUniform1i(glGetUniformLocation(progBlur_, "uTex"), 0);
            GLint dirLoc = glGetUniformLocation(progBlur_, "uDir");
            for (int i = 0; i < 3; i++) {
                float spread = 1.f + i;
                glBindFramebuffer(GL_FRAMEBUFFER, bloomB_.fbo);
                glBindTexture(GL_TEXTURE_2D, bloomA_.color);
                glUniform2f(dirLoc, spread, 0);
                glDrawArrays(GL_TRIANGLES, 0, 3);
                glBindFramebuffer(GL_FRAMEBUFFER, bloomA_.fbo);
                glBindTexture(GL_TEXTURE_2D, bloomB_.color);
                glUniform2f(dirLoc, 0, spread);
                glDrawArrays(GL_TRIANGLES, 0, 3);
            }
            stats.drawCalls += 7;
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, width, height);
        glUseProgram(progComposite_);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, hdr_.color);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, fp.bloom ? bloomA_.color : hdr_.color);
        glUniform1i(glGetUniformLocation(progComposite_, "uScene"), 0);
        glUniform1i(glGetUniformLocation(progComposite_, "uBloom"), 1);
        glUniform1f(glGetUniformLocation(progComposite_, "uBloomStr"), fp.bloom ? 0.55f : 0.f);
        glUniform1f(glGetUniformLocation(progComposite_, "uExposure"), fp.exposure);
        glUniform1f(glGetUniformLocation(progComposite_, "uSat"), fp.saturation);
        glUniform1f(glGetUniformLocation(progComposite_, "uTime"), fp.time);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, hdr_.depth);
        glUniform1i(glGetUniformLocation(progComposite_, "uDepth"), 2);
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, fp.ssao ? ssao_.color : hdr_.color);
        glUniform1i(glGetUniformLocation(progComposite_, "uAO"), 3);
        glUniform1i(glGetUniformLocation(progComposite_, "uAOOn"), fp.ssao ? 1 : 0);
        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, hdr_.color2);
        glUniform1i(glGetUniformLocation(progComposite_, "uMat"), 4);
        glActiveTexture(GL_TEXTURE0);
        glUniform1i(glGetUniformLocation(progComposite_, "uSSROn"), fp.ssr ? 1 : 0);
        {
            Mat4 invP = fp.proj.inverse(), invVP = viewProj.inverse();
            if (!hasPrevVP_) { prevVP_ = viewProj; hasPrevVP_ = true; }
            glUniformMatrix4fv(glGetUniformLocation(progComposite_, "uProj"), 1, GL_FALSE, fp.proj.m);
            glUniformMatrix4fv(glGetUniformLocation(progComposite_, "uInvProj"), 1, GL_FALSE, invP.m);
            glUniformMatrix4fv(glGetUniformLocation(progComposite_, "uView"), 1, GL_FALSE, fp.view.m);
            glUniformMatrix4fv(glGetUniformLocation(progComposite_, "uInvVP"), 1, GL_FALSE, invVP.m);
            glUniformMatrix4fv(glGetUniformLocation(progComposite_, "uPrevVP"), 1, GL_FALSE, prevVP_.m);
            glUniform1f(glGetUniformLocation(progComposite_, "uMotionBlur"), fp.motionBlur);
            glUniform1f(glGetUniformLocation(progComposite_, "uDofFocus"), fp.dofFocus);
            prevVP_ = viewProj;
        }
        {
            Vec4 sc = viewProj * Vec4(fp.camPos + fp.sunDir * 5000.f, 1.f);
            float vis = 0.f, su = 0.5f, sv = 0.5f;
            if (sc.w > 0.f) {
                su = sc.x / sc.w * 0.5f + 0.5f; sv = sc.y / sc.w * 0.5f + 0.5f;
                float edge = std::max(std::fabs(su - 0.5f), std::fabs(sv - 0.5f));
                vis = clampf(1.f - (edge - 0.5f) / 0.4f, 0.f, 1.f) * smoothstepf(0.0f, 0.15f, fp.sunDir.y);
                vis *= fp.night > 0.5f ? 0.15f : 1.f;
                vis *= 1.f - fp.cloudCover * 0.6f;
            }
            glUniform2f(glGetUniformLocation(progComposite_, "uSunUV"), su, sv);
            glUniform1f(glGetUniformLocation(progComposite_, "uSunVis"), vis);
            glUniform3f(glGetUniformLocation(progComposite_, "uSunCol"), fp.sunColor.x * 0.6f, fp.sunColor.y * 0.55f, fp.sunColor.z * 0.45f);
        }
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glActiveTexture(GL_TEXTURE0);
        stats.drawCalls++;
    }

    void render2D(int width, int height, const std::vector<Vert2D>& tris) override {
        if (tris.empty()) return;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, width, height);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(prog2D_);
        glUniform2f(glGetUniformLocation(prog2D_, "uScreen"), (float)width, (float)height);
        glUniform1i(glGetUniformLocation(prog2D_, "uFont"), 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, fontTex_);
        glBindVertexArray(vao2D_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo2D_);
        glBufferData(GL_ARRAY_BUFFER, tris.size() * sizeof(Vert2D), tris.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)tris.size());
        glDisable(GL_BLEND);
        stats.drawCalls++;
    }

    bool readPixels(int width, int height, std::vector<uint8_t>& rgb) override {
        rgb.resize((size_t)width * height * 3);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadBuffer(GL_BACK);
        if (gGLES) {  // ES only guarantees RGBA reads
            std::vector<uint8_t> rgba((size_t)width * height * 4);
            glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
            for (size_t i = 0; i < (size_t)width * height; i++) { rgb[i * 3] = rgba[i * 4]; rgb[i * 3 + 1] = rgba[i * 4 + 1]; rgb[i * 3 + 2] = rgba[i * 4 + 2]; }
        } else
        glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
        return glGetError() == GL_NO_ERROR;
    }

private:
    struct SkyU { GLint invVP, sunDir, sunColor, skyTop, skyHorizon, moonDir, fog, time, night, cloud, lightning; } uSky_{};
    struct BoxU {
        GLint viewProj, time, wind, camPos, sunDir, sunColor, ambSky, ambGround, skyTop, skyHorizon, fogColor, fogDensity,
            night, wet, shadowMap, shadowVP, shadowOn, numLights, lightPos, lightCol, spotOn, spotPos, spotDir, spotCol, spotCos;
    } uBox_{};
    GLint uShadowVPS_ = -1;

    void cacheUniforms() {
        auto L = [](GLuint p, const char* n) { return glGetUniformLocation(p, n); };
        uSky_ = {L(progSky_, "uInvViewProj"), L(progSky_, "uSunDir"), L(progSky_, "uSunColor"), L(progSky_, "uSkyTop"),
                 L(progSky_, "uSkyHorizon"), L(progSky_, "uMoonDir"), L(progSky_, "uFogColor"), L(progSky_, "uTime"),
                 L(progSky_, "uNight"), L(progSky_, "uCloud"), L(progSky_, "uLightning")};
        GLuint b = progBox_;
        uBox_ = {L(b, "uViewProj"), L(b, "uTime"), L(b, "uWind"), L(b, "uCamPos"), L(b, "uSunDir"), L(b, "uSunColor"),
                 L(b, "uAmbSky"), L(b, "uAmbGround"), L(b, "uSkyTop"), L(b, "uSkyHorizon"), L(b, "uFogColor"),
                 L(b, "uFogDensity"), L(b, "uNight"), L(b, "uWet"), L(b, "uShadowMap"), L(b, "uShadowVP"),
                 L(b, "uShadowOn"), L(b, "uNumLights"), L(b, "uLightPos"), L(b, "uLightCol"), L(b, "uSpotOn"),
                 L(b, "uSpotPos"), L(b, "uSpotDir"), L(b, "uSpotCol"), L(b, "uSpotCos")};
        uShadowVPS_ = L(progShadow_, "uViewProj");
    }

    void setBoxUniforms(const FrameParams& fp, const Mat4& vp, bool shadows, const Mat4& svp) {
        auto v3 = [](GLint l, const Vec3& v) { glUniform3f(l, v.x, v.y, v.z); };
        glUniformMatrix4fv(uBox_.viewProj, 1, GL_FALSE, vp.m);
        glUniform1f(uBox_.time, fp.time);
        glUniform1f(uBox_.wind, fp.wind);
        v3(uBox_.camPos, fp.camPos); v3(uBox_.sunDir, fp.sunDir); v3(uBox_.sunColor, fp.sunColor);
        v3(uBox_.ambSky, fp.ambSky); v3(uBox_.ambGround, fp.ambGround); v3(uBox_.skyTop, fp.skyTop);
        v3(uBox_.skyHorizon, fp.skyHorizon); v3(uBox_.fogColor, fp.fogColor);
        glUniform1f(uBox_.fogDensity, fp.fogDensity);
        glUniform1f(uBox_.night, fp.night);
        glUniform1f(uBox_.wet, fp.wet);
        glUniform1i(uBox_.shadowOn, shadows ? 1 : 0);
        glUniformMatrix4fv(uBox_.shadowVP, 1, GL_FALSE, svp.m);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, shadows ? shadowTex_ : 0);
        glUniform1i(uBox_.shadowMap, 1);
        glActiveTexture(GL_TEXTURE0);
        int n = std::min<int>(32, (int)fp.lights.size());
        float lp[32 * 4], lc[32 * 4];
        for (int i = 0; i < n; i++) {
            const PointLight& l = fp.lights[i];
            lp[i * 4] = l.pos.x; lp[i * 4 + 1] = l.pos.y; lp[i * 4 + 2] = l.pos.z; lp[i * 4 + 3] = l.radius;
            lc[i * 4] = l.color.x; lc[i * 4 + 1] = l.color.y; lc[i * 4 + 2] = l.color.z; lc[i * 4 + 3] = 0;
        }
        glUniform1i(uBox_.numLights, n);
        if (n) { glUniform4fv(uBox_.lightPos, n, lp); glUniform4fv(uBox_.lightCol, n, lc); }
        glUniform1i(uBox_.spotOn, fp.spotOn ? 1 : 0);
        v3(uBox_.spotPos, fp.spotPos); v3(uBox_.spotDir, fp.spotDir); v3(uBox_.spotCol, fp.spotColor);
        glUniform1f(uBox_.spotCos, fp.spotCos);
        bool tex = fp.textures && texLayers_ > 0;
        glUniform1i(glGetUniformLocation(progBox_, "uTexOn"), tex ? 1 : 0);
        if (tex) {
            const GLuint arrs[3] = {albedoArr_, normalArr_, roughArr_};
            const char* names[3] = {"uAlbedoArr", "uNormalArr", "uRoughArr"};
            for (int i = 0; i < 3; i++) {
                glActiveTexture(GL_TEXTURE3 + i);
                glBindTexture(GL_TEXTURE_2D_ARRAY, arrs[i]);
                glUniform1i(glGetUniformLocation(progBox_, names[i]), 3 + i);
            }
            glUniform3fv(glGetUniformLocation(progBox_, "uLayerMean"), kLayers, layerMean_);
            glActiveTexture(GL_TEXTURE0);
        }
    }

    static float distToChunk(const Vec3& p, const StaticChunk& c) {
        float dx = std::max({c.bmin.x - p.x, 0.f, p.x - c.bmax.x});
        float dz = std::max({c.bmin.z - p.z, 0.f, p.z - c.bmax.z});
        return std::sqrt(dx * dx + dz * dz);
    }

    void drawRange(GLuint vbo, int first, int count) {
        if (count <= 0) return;
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        size_t base = (size_t)first * sizeof(BoxInstance);
        for (int i = 0; i < 4; i++)
            glVertexAttribPointer(2 + i, 4, GL_FLOAT, GL_FALSE, sizeof(BoxInstance), (void*)(base + i * 16));
        glDrawArraysInstanced(GL_TRIANGLES, 0, 36, count);
        stats.drawCalls++;
        stats.instances += count;
    }

    void ensureShadow(int res) {
        if (shadowFbo_ && res == shadowRes_) return;
        if (shadowFbo_) { glDeleteFramebuffers(1, &shadowFbo_); glDeleteTextures(1, &shadowTex_); }
        shadowRes_ = res;
        glGenTextures(1, &shadowTex_);
        glBindTexture(GL_TEXTURE_2D, shadowTex_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, res, res, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
        glGenFramebuffers(1, &shadowFbo_);
        glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTex_, 0);
        GLenum none = GL_NONE;
        glDrawBuffers(1, &none);
        glReadBuffer(GL_NONE);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) std::fprintf(stderr, "Shadow FBO incomplete\n");
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void ensureTarget(RenderTarget& t, int w, int h, bool depth) {
        if (t.fbo && t.w == w && t.h == h) return;
        destroyTarget(t);
        t.w = w; t.h = h;
        glGenTextures(1, &t.color);
        glBindTexture(GL_TEXTURE_2D, t.color);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1, &t.fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.color, 0);
        if (depth) {  // scene target: + material buffer (reflection mask) for SSR
            glGenTextures(1, &t.color2);
            glBindTexture(GL_TEXTURE_2D, t.color2);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, t.color2, 0);
            GLenum bufs[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
            glDrawBuffers(2, bufs);
            glGenTextures(1, &t.depth);
            glBindTexture(GL_TEXTURE_2D, t.depth);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, w, h, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, t.depth, 0);
        }
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) std::fprintf(stderr, "Render target incomplete\n");
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }
    void destroyTarget(RenderTarget& t) {
        if (t.fbo) glDeleteFramebuffers(1, &t.fbo);
        if (t.color) glDeleteTextures(1, &t.color);
        if (t.depth) glDeleteTextures(1, &t.depth);
        if (t.color2) glDeleteTextures(1, &t.color2);
        t = RenderTarget();
    }

    GLuint progBox_ = 0, progShadow_ = 0, progSky_ = 0, progBright_ = 0, progBlur_ = 0, progComposite_ = 0, prog2D_ = 0;
    GLuint vao_ = 0, cubeVbo_ = 0, staticVbo_ = 0, dynVbo_ = 0, emptyVao_ = 0, vao2D_ = 0, vbo2D_ = 0, fontTex_ = 0;
    GLuint shadowFbo_ = 0, shadowTex_ = 0;
    int shadowRes_ = 0, staticCount_ = 0;
    RenderTarget hdr_, bloomA_, bloomB_, ssao_;
    Mat4 prevVP_;
    bool hasPrevVP_ = false;
    // ---- Photo-scanned model library ----
    struct SubMesh { int firstIndex = 0, indexCount = 0, layer = 0; bool cutout = false; };
    struct MeshEntry { std::vector<SubMesh> subs; int instFirst = 0, instCount = 0; };
    MeshEntry meshes_[MESH_COUNT];
    GLuint meshVao_ = 0, meshVbo_ = 0, meshIbo_ = 0, meshInstVbo_ = 0, meshTex_ = 0;
    bool meshesLoaded_ = false;
    std::vector<BoxInstance> meshInst_;

    void loadMeshes(Platform* platform) {
        std::string base = platform->basePath();
        const std::string candidates[] = {base + "Assets/Models/", base + "../Assets/Models/", base + "../../Assets/Models/",
                                          base + "../../../Assets/Models/", base + "../share/nextgen-open-world/Assets/Models/",
                                          "/usr/share/nextgen-open-world/Assets/Models/", "Assets/Models/", "../../Assets/Models/"};
        std::string dir;
        for (const std::string& c : candidates) { std::ifstream f(c + std::string(meshFileName(0)) + ".mesh", std::ios::binary); if (f) { dir = c; break; } }
        if (dir.empty()) { std::printf("[render] model library not found; props use proxy boxes\n"); return; }
        std::vector<float> verts;
        std::vector<uint32_t> idx;
        std::vector<std::string> texFiles;
        for (int id = 0; id < MESH_COUNT; id++) {
            std::ifstream f(dir + meshFileName(id) + ".mesh", std::ios::binary);
            if (!f) { std::printf("[render] missing model %s\n", meshFileName(id)); return; }
            char magic[4]; uint32_t n; float bb[6];
            f.read(magic, 4); f.read((char*)&n, 4); f.read((char*)bb, 24);
            if (std::memcmp(magic, "NGM1", 4) != 0) return;
            for (uint32_t s = 0; s < n; s++) {
                char tex[64]; uint32_t hdr[3];
                f.read(tex, 64); f.read((char*)hdr, 12);
                uint32_t base = (uint32_t)(verts.size() / 8);
                size_t v0 = verts.size(), i0 = idx.size();
                verts.resize(v0 + hdr[1] * 8); idx.resize(i0 + hdr[2]);
                f.read((char*)&verts[v0], hdr[1] * 32); f.read((char*)&idx[i0], hdr[2] * 4);
                for (size_t k = i0; k < idx.size(); k++) idx[k] += base;
                SubMesh sm; sm.firstIndex = (int)i0; sm.indexCount = (int)hdr[2]; sm.layer = (int)texFiles.size(); sm.cutout = hdr[0] & 1;
                tex[63] = 0;
                texFiles.push_back(dir + tex);
                meshes_[id].subs.push_back(sm);
            }
            if (!f) { std::printf("[render] corrupt model %s\n", meshFileName(id)); return; }
        }
        const int T = 512;
        glGenTextures(1, &meshTex_);
        glBindTexture(GL_TEXTURE_2D_ARRAY, meshTex_);
        glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_SRGB8_ALPHA8, T, T, (GLsizei)texFiles.size(), 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        for (size_t L = 0; L < texFiles.size(); L++) {
            int w, h, c;
            unsigned char* px = stbi_load(texFiles[L].c_str(), &w, &h, &c, 4);
            if (!px || w != T || h != T) { if (px) stbi_image_free(px); std::printf("[render] bad model texture %s\n", texFiles[L].c_str()); continue; }
            glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, (GLint)L, T, T, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
            stbi_image_free(px);
        }
        glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glGenVertexArrays(1, &meshVao_);
        glBindVertexArray(meshVao_);
        glGenBuffers(1, &meshVbo_);
        glBindBuffer(GL_ARRAY_BUFFER, meshVbo_);
        glBufferData(GL_ARRAY_BUFFER, verts.size() * 4, verts.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 32, (void*)0);
        glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 32, (void*)12);
        glEnableVertexAttribArray(6); glVertexAttribPointer(6, 2, GL_FLOAT, GL_FALSE, 32, (void*)24);
        glGenBuffers(1, &meshIbo_);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, meshIbo_);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * 4, idx.data(), GL_STATIC_DRAW);
        for (int i = 2; i <= 5; i++) { glEnableVertexAttribArray(i); glVertexAttribDivisor(i, 1); }
        glGenBuffers(1, &meshInstVbo_);
        glBindVertexArray(0);
        meshesLoaded_ = true;
        std::printf("[render] loaded %d photo-scanned models (%zu triangles, %zu textures)\n", (int)MESH_COUNT, idx.size() / 3, texFiles.size());
    }

    void uploadMeshInstances(const FrameParams& fp) {
        for (MeshEntry& m : meshes_) m.instCount = 0;
        if (!meshesLoaded_) return;
        for (const MeshDraw& d : fp.meshes) if (d.mesh >= 0 && d.mesh < MESH_COUNT) meshes_[d.mesh].instCount++;
        int off = 0;
        for (MeshEntry& m : meshes_) { m.instFirst = off; off += m.instCount; m.instCount = 0; }
        meshInst_.resize(off);
        for (const MeshDraw& d : fp.meshes) {
            if (d.mesh < 0 || d.mesh >= MESH_COUNT) continue;
            MeshEntry& m = meshes_[d.mesh];
            meshInst_[m.instFirst + m.instCount++] = d.xf;
        }
        glBindBuffer(GL_ARRAY_BUFFER, meshInstVbo_);
        glBufferData(GL_ARRAY_BUFFER, std::max<size_t>(1, meshInst_.size()) * sizeof(BoxInstance), nullptr, GL_STREAM_DRAW);
        if (!meshInst_.empty()) glBufferSubData(GL_ARRAY_BUFFER, 0, meshInst_.size() * sizeof(BoxInstance), meshInst_.data());
    }

    void drawMeshes(bool mainPass) {
        if (!meshesLoaded_ || meshInst_.empty()) return;
        GLint prog = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
        bool box = (GLuint)prog == progBox_;
        GLint lMode = box ? glGetUniformLocation(progBox_, "uMeshMode") : -1, lLayer = box ? glGetUniformLocation(progBox_, "uMeshLayer") : -1;
        GLint lCut = box ? glGetUniformLocation(progBox_, "uMeshCutout") : -1;
        if (box) {
            glActiveTexture(GL_TEXTURE6);
            glBindTexture(GL_TEXTURE_2D_ARRAY, meshTex_);
            glUniform1i(glGetUniformLocation(progBox_, "uMeshArr"), 6);
            glActiveTexture(GL_TEXTURE0);
            glUniform1i(lMode, 1);
        }
        glDisable(GL_CULL_FACE);
        glBindVertexArray(meshVao_);
        glBindBuffer(GL_ARRAY_BUFFER, meshInstVbo_);
        for (const MeshEntry& m : meshes_) {
            if (!m.instCount) continue;
            size_t base = (size_t)m.instFirst * sizeof(BoxInstance);
            for (int i = 0; i < 4; i++) glVertexAttribPointer(2 + i, 4, GL_FLOAT, GL_FALSE, sizeof(BoxInstance), (void*)(base + i * 16));
            for (const SubMesh& s : m.subs) {
                if (box) { glUniform1f(lLayer, (float)s.layer); glUniform1i(lCut, s.cutout ? 1 : 0); }
                glDrawElementsInstanced(GL_TRIANGLES, s.indexCount, GL_UNSIGNED_INT, (void*)((size_t)s.firstIndex * 4), m.instCount);
                stats.drawCalls++;
                stats.instances += m.instCount;
            }
        }
        if (box) glUniform1i(lMode, 0);
        if (mainPass) glEnable(GL_CULL_FACE);
        glBindVertexArray(vao_);
    }
    GLuint progSsao_ = 0;
    static constexpr int kLayers = 12;
    GLuint albedoArr_ = 0, normalArr_ = 0, roughArr_ = 0;
    int texLayers_ = 0;
    float layerMean_[kLayers * 3] = {};

    // Loads the CC0 photo-scanned texture layers (Assets/Textures, see CREDITS.md) into three
    // 2D texture arrays with mipmaps. Missing files simply disable texturing (procedural fallback).
    void loadTextureLayers(Platform* platform) {
        static const char* names[kLayers] = {"asphalt", "paving", "sand", "grass", "stucco", "facade", "brick", "bark", "metal", "concrete", "plaster", "rooftiles"};
        std::string base = platform->basePath();
        const std::string candidates[] = {base + "Assets/Textures/", base + "../Assets/Textures/", base + "../../Assets/Textures/",
                                          base + "../../../Assets/Textures/", base + "../share/nextgen-open-world/Assets/Textures/",
                                          "/usr/share/nextgen-open-world/Assets/Textures/", "Assets/Textures/", "../../Assets/Textures/"};
        std::string dir;
        for (const std::string& c : candidates) {
            std::ifstream f(c + "asphalt_albedo.jpg", std::ios::binary);
            if (f) { dir = c; break; }
        }
        if (dir.empty()) { std::printf("[render] texture layers not found; using procedural materials\n"); return; }
        const char* maps[3] = {"albedo", "normal", "rough"};
        GLuint* targets[3] = {&albedoArr_, &normalArr_, &roughArr_};
        int size = 0;
        for (int mi = 0; mi < 3; mi++) {
            glGenTextures(1, targets[mi]);
            glBindTexture(GL_TEXTURE_2D_ARRAY, *targets[mi]);
            for (int L = 0; L < kLayers; L++) {
                int w, h, n;
                std::string path = dir + names[L] + "_" + maps[mi] + ".jpg";
                unsigned char* px = stbi_load(path.c_str(), &w, &h, &n, 4);
                if (!px) { std::printf("[render] missing %s\n", path.c_str()); return; }
                if (size == 0) size = w;
                if (w != size || h != size) { stbi_image_free(px); std::printf("[render] %s has wrong size\n", path.c_str()); return; }
                if (L == 0) glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, mi == 0 ? GL_SRGB8_ALPHA8 : GL_RGBA8, size, size, kLayers, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
                glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, L, size, size, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
                if (mi == 0) {  // mean linear color, used to turn albedo into a tintable detail map
                    double acc[3] = {0, 0, 0};
                    int cnt = 0;
                    for (int i = 0; i < size * size; i += 37, cnt++)
                        for (int c = 0; c < 3; c++) acc[c] += std::pow(px[i * 4 + c] / 255.0, 2.2);
                    for (int c = 0; c < 3; c++) layerMean_[L * 3 + c] = (float)(acc[c] / cnt);
                }
                stbi_image_free(px);
            }
            glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
            glTexParameterf(GL_TEXTURE_2D_ARRAY, 0x84FE /* GL_TEXTURE_MAX_ANISOTROPY */, 8.f);
            glGetError();  // anisotropy is optional
        }
        texLayers_ = kLayers;
        std::printf("[render] loaded %d PBR texture layers (%dx%d) from %s\n", kLayers, size, size, dir.c_str());
    }
    std::vector<StaticChunk> chunks_;
};

Renderer* createRendererGL33() { return new RendererGL33(); }

}  // namespace tw
