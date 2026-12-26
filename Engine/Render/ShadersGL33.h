// GLSL 3.30 shaders for the modern renderer. Kept as C++ raw strings so the game ships as a
// single self-contained executable (no loose shader files to lose or mismatch).
#pragma once

namespace tw {
namespace shaders {

static const char* kBoxVS = R"GLSL(
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNrm;
layout(location=2) in vec4 iR0;
layout(location=3) in vec4 iR1;
layout(location=4) in vec4 iR2;
layout(location=5) in vec4 iCol;
layout(location=6) in vec2 aUV;
uniform mat4 uViewProj;
uniform float uTime;
uniform float uWind;
out vec3 vWorld; out vec3 vNrm; out vec4 vCol; out vec3 vLocal; out vec3 vLocalN; out vec3 vScale; out vec2 vUV;
void main(){
    vec4 p = vec4(aPos, 1.0);
    vec3 w = vec3(dot(iR0,p), dot(iR1,p), dot(iR2,p));
    mat3 M = mat3(iR0.x, iR1.x, iR2.x,  iR0.y, iR1.y, iR2.y,  iR0.z, iR1.z, iR2.z);
    vec3 sc = vec3(length(M[0]), length(M[1]), length(M[2]));
    float mat = floor(iCol.w + 0.0005);
    if (mat == 5.0) {
        float h = clamp(aPos.y + 0.5, 0.0, 1.0);
        w.x += sin(uTime*1.7 + w.x*0.3 + w.z*0.2) * 0.12 * h * uWind;
        w.z += cos(uTime*1.3 + w.z*0.3) * 0.08 * h * uWind;
    }
    vWorld = w; vNrm = normalize(M * aNrm);
    vCol = vec4(pow(max(iCol.rgb, vec3(0.0)), vec3(2.2)), iCol.w);
    vLocal = aPos * sc; vLocalN = aNrm; vScale = sc; vUV = aUV;
    gl_Position = uViewProj * vec4(w, 1.0);
}
)GLSL";

static const char* kBoxFS = R"GLSL(
#version 330 core
in vec3 vWorld; in vec3 vNrm; in vec4 vCol; in vec3 vLocal; in vec3 vLocalN; in vec3 vScale; in vec2 vUV;
layout(location=0) out vec4 oColor;
layout(location=1) out vec4 oMat;  // r = screen-space reflection strength (horizontal surfaces)
uniform int uMeshMode;
uniform sampler2DArray uMeshArr;
uniform float uMeshLayer;
uniform int uMeshCutout;
uniform vec3 uCamPos, uSunDir, uSunColor, uAmbSky, uAmbGround, uSkyTop, uSkyHorizon, uFogColor;
uniform float uFogDensity, uNight, uWet, uTime;
uniform sampler2DShadow uShadowMap;
uniform mat4 uShadowVP;
uniform int uShadowOn;
uniform int uNumLights;
uniform vec4 uLightPos[32];
uniform vec4 uLightCol[32];
uniform int uSpotOn;
uniform vec3 uSpotPos, uSpotDir, uSpotCol;
uniform float uSpotCos;
uniform sampler2DArray uAlbedoArr;
uniform sampler2DArray uNormalArr;
uniform sampler2DArray uRoughArr;
uniform int uTexOn;
uniform vec3 uLayerMean[12];

float hash12(vec2 p){ vec3 p3 = fract(vec3(p.xyx)*0.1031); p3 += dot(p3, p3.yzx+33.33); return fract((p3.x+p3.y)*p3.z); }
float noise(vec2 p){ vec2 i=floor(p), f=fract(p); f=f*f*(3.0-2.0*f);
    float a=hash12(i), b=hash12(i+vec2(1,0)), c=hash12(i+vec2(0,1)), d=hash12(i+vec2(1,1));
    return mix(mix(a,b,f.x), mix(c,d,f.x), f.y); }
vec3 sky(vec3 d){
    float t = clamp(d.y*1.6, 0.0, 1.0);
    vec3 c = mix(uSkyHorizon, uSkyTop, sqrt(t));
    if (d.y < 0.0) c = mix(uSkyHorizon, uAmbGround*0.6, clamp(-d.y*3.0, 0.0, 1.0));
    c += uSunColor * pow(max(dot(d, uSunDir), 0.0), 300.0) * 3.0;
    return c;
}
float shadowFactor(vec3 wp, vec3 N){
    if (uShadowOn == 0) return 1.0;
    vec4 sp = uShadowVP * vec4(wp + N*0.12, 1.0);
    vec3 p = sp.xyz / sp.w * 0.5 + 0.5;
    if (p.x<0.0 || p.x>1.0 || p.y<0.0 || p.y>1.0 || p.z>1.0) return 1.0;
    vec2 ts = 1.0 / vec2(textureSize(uShadowMap, 0));
    float s = 0.0;
    for (int x=-1; x<=1; x++) for (int y=-1; y<=1; y++)
        s += texture(uShadowMap, vec3(p.xy + vec2(x,y)*ts, p.z - 0.0012));
    return s / 9.0;
}
void main(){
    vec3 N = normalize(vNrm);
    vec3 albedo = vCol.rgb;
    float m = floor(vCol.w + 0.0005);
    float seed = fract(vCol.w);
    float rough = 0.85, f0 = 0.03, refl = 0.0;
    vec3 emit = vec3(0.0);
    vec3 an = abs(vLocalN);
    bool top = vLocalN.y > 0.5;
    bool facade = false;
    if (uMeshMode == 1) {  // photo-scanned model: textured, two-sided, alpha-tested foliage
        vec4 t = texture(uMeshArr, vec3(vUV, uMeshLayer));
        if (uMeshCutout == 1 && t.a < 0.5) discard;
        albedo = t.rgb * vCol.rgb;
        if (!gl_FrontFacing) N = -N;
        m = -1.0; rough = 0.65; f0 = 0.04;
        an = vec3(0.0, 0.0, 1.0); top = false;
    }

    if (m == 1.0) {
        if (an.y < 0.5) {
            vec2 fc = an.x > 0.5 ? vec2(vLocal.z, vLocal.y) : vec2(vLocal.x, vLocal.y);
            float faceW = an.x > 0.5 ? vScale.z : vScale.x;
            float floorH = 3.6, winW = 2.2 + seed*2.2;
            float yb = fc.y + vScale.y*0.5;
            vec2 cell = vec2(fc.x/winW + 0.5, yb/floorH);
            vec2 f = fract(cell); vec2 id = floor(cell);
            float curtain = step(0.6, seed);
            float wx0 = mix(0.14, 0.03, curtain), wy0 = mix(0.24, 0.08, curtain);
            float win = step(wx0,f.x)*step(f.x,1.0-wx0)*step(wy0,f.y)*step(f.y,0.88)
                      * step(1.0,id.y) * step(yb, vScale.y-1.2) * step(abs(fc.x), faceW*0.5-0.7);
            if (win > 0.5) {
                albedo = vec3(0.04,0.06,0.08) + albedo*0.12;
                rough = 0.06; f0 = 0.09; refl = 0.75;
                float h = hash12(id + vec2(seed*91.0, an.x*7.0 + (vLocalN.x+vLocalN.z)*3.0));
                float lit = step(0.56, h);
                vec3 wc = mix(vec3(1.0,0.75,0.45), vec3(0.7,0.85,1.0), step(0.86, h));
                emit = wc * lit * uNight * 1.6;
            } else {
                facade = true;
                albedo *= 0.88 + 0.12*step(0.5, fract(cell.y*0.5));
                albedo *= 0.82 + 0.18*noise(vec2((vWorld.x + vWorld.z)*0.35, vWorld.y*0.04));
            }
            // Ground-floor shop fronts on larger buildings: big glass, warm interiors.
            if (vScale.y > 8.0 && yb > 0.4 && yb < 3.6 && abs(fc.x) < faceW*0.5 - 1.0 && fract(fc.x/7.0) > 0.12) {
                albedo = vec3(0.05,0.05,0.06); rough = 0.05; f0 = 0.08; refl = 0.6;
                float shop = step(0.35, hash12(floor(vec2(fc.x/7.0, seed*37.0 + an.x*5.0))));
                emit = vec3(1.0,0.72,0.42) * shop * (0.12 + uNight*1.1);
            }
        }
    } else if (m == 2.0) {
        emit = albedo; albedo *= 0.1;
    } else if (m == 3.0) {
        rough = 0.18; f0 = 0.06; refl = 0.45;
    } else if (m == 4.0) {
        rough = 0.04; f0 = 0.08; refl = 0.9; albedo *= 0.2;
    } else if (m == 5.0) {
        albedo *= 0.75 + 0.5*noise(vWorld.xz*0.9 + vWorld.y*1.3);
    } else if ((m == 6.0 || m == 12.0) && top) {
        float n = noise(vWorld.xz*0.9)*0.05 + noise(vWorld.xz*0.06)*0.07;
        albedo = vec3(0.035,0.036,0.04) + n*0.4; rough = 0.75;
        float ax = abs(vLocal.x), z = vLocal.z;
        if (m == 6.0) {
            if (ax > 0.12 && ax < 0.34) albedo = vec3(0.55,0.38,0.03);
            if ((abs(ax-5.0) < 0.12 && fract(z/6.0) < 0.5) || abs(ax-9.2) < 0.12) albedo = vec3(0.6);
        } else {
            float hw = vScale.x*0.5;
            if (ax < 0.5 && fract(z/30.0) < 0.5) albedo = vec3(0.85);
            if (abs(ax-(hw-2.0)) < 0.4) albedo = vec3(0.85);
            if (abs(z) > vScale.z*0.5-40.0 && abs(z) < vScale.z*0.5-10.0 && fract(vLocal.x/3.0) < 0.5 && ax < hw-5.0) albedo = vec3(0.85);
        }
    } else if (m == 7.0 && top) {
        float n = noise(vWorld.xz*0.9)*0.05;
        albedo = vec3(0.035,0.036,0.04) + n*0.4; rough = 0.75;
        float ax = abs(vLocal.x), az = abs(vLocal.z);
        float cw = step(6.6,az)*step(az,9.0)*step(ax,6.2)*step(0.5,fract(vLocal.x/1.2))
                 + step(6.6,ax)*step(ax,9.0)*step(az,6.2)*step(0.5,fract(vLocal.z/1.2));
        if (cw > 0.5) albedo = vec3(0.6);
    } else if (m == 8.0) {
        if (top) {
            vec2 p = vWorld.xz; float t = uTime;
            float nx = (noise(p*0.12 + vec2(t*0.25, t*0.1)) - 0.5)*0.5 + sin(p.x*0.35 + t*1.4)*0.05 + (noise(p*0.9+t)-0.5)*0.12;
            float nz = (noise(p*0.14 - vec2(t*0.2, -t*0.15)) - 0.5)*0.5 + cos(p.y*0.3 + t*1.1)*0.05 + (noise(p*0.8-t)-0.5)*0.12;
            N = normalize(vec3(nx, 1.0, nz));
        }
        rough = 0.03; f0 = 0.03; refl = 1.0;
    } else if (m == 9.0) {
        albedo *= 0.78 + 0.35*noise(vWorld.xz*0.25) + 0.12*noise(vWorld.xz*2.0);
    } else if (m == 10.0 && top) {
        vec2 g = fract(vWorld.xz/1.5);
        float line = step(g.x, 0.04) + step(g.y, 0.04);
        albedo *= 1.0 - 0.25*min(line, 1.0);
        albedo *= 0.92 + 0.12*noise(vWorld.xz*0.5);
    } else if (m == 13.0) {
        rough = 0.3; f0 = 0.4; refl = 0.35;
    } else if (m == 11.0) {
        rough = 0.6; f0 = 0.03;
    }

    // ---- Photo-scanned PBR layers (CC0, Poly Haven): albedo detail, normal and roughness maps ----
    if (uTexOn == 1) {
        int layer = -1; float tile = 3.0; float strength = 1.0;
        vec3 lc = vCol.rgb;
        if ((m == 6.0 || m == 7.0 || m == 12.0) && top) { layer = 0; tile = 5.0; }
        else if (m == 10.0) { layer = top ? 1 : 9; tile = top ? 2.5 : 2.0; }
        else if (m == 9.0) {
            if (lc.r > lc.g && lc.g > lc.b && lc.r - lc.b > 0.25) { layer = 2; tile = 4.0; }
            else if (lc.g > lc.r) { layer = 3; tile = 3.0; }
            else { layer = 9; tile = 4.0; }
        }
        else if (m == 1.0 && top) { layer = 9; tile = 4.0; }
        else if (m == 1.0 && facade) {
            layer = seed < 0.2 ? 4 : seed < 0.4 ? 10 : seed < 0.6 ? 5 : (vScale.y < 30.0 ? 6 : 9);
            tile = layer == 6 ? 2.5 : 3.5; strength = 0.9;
        }
        else if (m == 14.0) { layer = 7; tile = 1.2; }
        else if (m == 13.0 && max(vScale.x, max(vScale.y, vScale.z)) > 3.0) { layer = 8; tile = 2.0; strength = 0.7; }
        else if (m == 15.0) { layer = 11; tile = 2.0; }
        if (layer >= 0) {
            vec2 uv;
            vec3 T, Bt;
            vec3 Ng = normalize(vNrm);
            if (an.y > 0.5) { uv = vWorld.xz / tile; T = vec3(1.0, 0.0, 0.0); Bt = vec3(0.0, 0.0, 1.0); }
            else {
                float fc = an.x > 0.5 ? vLocal.z : vLocal.x;
                uv = vec2(fc, vLocal.y + vScale.y * 0.5) / tile;
                T = normalize(cross(vec3(0.0, 1.0, 0.0), Ng)); Bt = vec3(0.0, 1.0, 0.0);
                if (length(T) < 0.5) T = vec3(1.0, 0.0, 0.0);
            }
            vec3 tex = texture(uAlbedoArr, vec3(uv, float(layer))).rgb;
            vec3 detail = tex / max(uLayerMean[layer], vec3(0.02));
            detail *= 0.85 + 0.3 * noise(vWorld.xz * 0.04 + vWorld.y * 0.03);  // break up tiling
            albedo = clamp(albedo * mix(vec3(1.0), detail, strength), 0.0, 1.0);
            vec3 nm = texture(uNormalArr, vec3(uv, float(layer))).xyz * 2.0 - 1.0;
            nm.xy *= 0.9 * strength;
            N = normalize(T * nm.x + Bt * nm.y + Ng * max(nm.z, 0.2));
            float tr = texture(uRoughArr, vec3(uv, float(layer))).r;
            rough = mix(rough, clamp(tr, 0.05, 1.0), 0.75);
        }
    }

    float wetMask = (top && (m==6.0||m==7.0||m==10.0||m==12.0||m==9.0)) ? uWet : uWet*0.35;
    if (m != 8.0 && m != 2.0) {
        albedo *= 1.0 - 0.4*wetMask;
        rough = mix(rough, 0.05, wetMask*0.9);
        refl = max(refl, wetMask*0.6);
        f0 = mix(f0, 0.07, wetMask);
    }

    vec3 V = normalize(uCamPos - vWorld);
    float sh = shadowFactor(vWorld, N);
    float ndl = max(dot(N, uSunDir), 0.0);
    vec3 H = normalize(uSunDir + V);
    float shin = mix(4.0, 900.0, pow(1.0-rough, 2.0));
    float specN = (shin + 8.0) / 25.13;
    float fres = f0 + (1.0-f0)*pow(1.0 - max(dot(N,V), 0.0), 5.0);
    vec3 amb = mix(uAmbGround, uAmbSky, N.y*0.5 + 0.5);
    vec3 col = albedo*(uSunColor*ndl*sh + amb) + uSunColor*pow(max(dot(N,H),0.0), shin)*specN*fres*sh*ndl;
    if (refl > 0.0) {
        vec3 R = reflect(-V, N);
        col = mix(col, sky(R), clamp(fres*refl*1.4, 0.0, 1.0));
    }
    for (int i = 0; i < uNumLights; i++) {
        vec3 L = uLightPos[i].xyz - vWorld;
        float d = length(L), r = uLightPos[i].w;
        if (d < r) {
            L /= d;
            float att = 1.0 - d/r; att *= att;
            float nl = max(dot(N, L), 0.0);
            vec3 h = normalize(L + V);
            float s = pow(max(dot(N,h),0.0), shin)*specN;
            col += uLightCol[i].rgb * att * (albedo*nl + s*fres*3.0*nl);
        }
    }
    if (uSpotOn == 1) {
        vec3 L = uSpotPos - vWorld; float d = length(L); L /= d;
        float cs = dot(-L, uSpotDir);
        if (cs > uSpotCos) {
            float k = smoothstep(uSpotCos, mix(uSpotCos, 1.0, 0.35), cs);
            col += uSpotCol * k * (albedo + vec3(0.05)) * max(dot(N, L), 0.0) * (2500.0/(d*d + 400.0));
        }
    }
    if (m == 8.0 || m == 3.0) {  // sharp sun glints on water and clear coat
        vec3 R = reflect(-V, N);
        col += uSunColor * pow(max(dot(R, uSunDir), 0.0), m == 8.0 ? 1800.0 : 900.0) * (m == 8.0 ? 9.0 : 3.0) * sh;
    }
    if (an.y < 0.5 && m != 2.0) {  // contact shadow where walls and wheels meet the ground
        float ao = mix(0.55, 1.0, smoothstep(0.0, 2.0, vWorld.y - 0.1));
        col *= ao;
    }
    col += emit;
    float dist = length(uCamPos - vWorld);
    vec3 vd = (vWorld - uCamPos) / max(dist, 1e-3);
    float hAvg = max(0.0, (uCamPos.y + vWorld.y) * 0.5);
    float fog = 1.0 - exp(-dist * uFogDensity * exp(-hAvg / 160.0));
    vec3 fogC = uFogColor + uSunColor * pow(max(dot(vd, uSunDir), 0.0), 8.0) * 0.12;
    col = mix(col, fogC, clamp(fog, 0.0, 1.0));
    oColor = vec4(col, 1.0);
    float ssrMask = 0.0;
    if (top && uMeshMode == 0 && (m == 8.0 || m == 6.0 || m == 7.0 || m == 10.0 || m == 12.0 || m == 9.0))
        ssrMask = clamp((m == 8.0 ? 0.9 : uWet * 0.8) * (0.35 + fres * 1.3), 0.0, 1.0) * (1.0 - clamp(fog, 0.0, 1.0));
    oMat = vec4(ssrMask, 0.0, 0.0, 1.0);
}
)GLSL";

static const char* kShadowVS = R"GLSL(
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=2) in vec4 iR0;
layout(location=3) in vec4 iR1;
layout(location=4) in vec4 iR2;
layout(location=5) in vec4 iCol;
uniform mat4 uViewProj;
void main(){
    vec4 p = vec4(aPos, 1.0);
    float mat = floor(iCol.w + 0.0005);
    vec3 w = vec3(dot(iR0,p), dot(iR1,p), dot(iR2,p));
    if (mat == 8.0 || mat == 2.0) w = vec3(0.0, -10000.0, 0.0);
    gl_Position = uViewProj * vec4(w, 1.0);
}
)GLSL";

static const char* kShadowFS = R"GLSL(
#version 330 core
void main(){}
)GLSL";

static const char* kFullscreenVS = R"GLSL(
#version 330 core
out vec2 vUV;
void main(){
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    vUV = p;
    gl_Position = vec4(p*2.0 - 1.0, 0.0, 1.0);
}
)GLSL";

static const char* kSkyFS = R"GLSL(
#version 330 core
in vec2 vUV;
layout(location=0) out vec4 oColor;
layout(location=1) out vec4 oMat;
uniform mat4 uInvViewProj;
uniform vec3 uSunDir, uSunColor, uSkyTop, uSkyHorizon, uMoonDir, uFogColor;
uniform float uTime, uNight, uCloud, uLightning;
float hash12(vec2 p){ vec3 p3 = fract(vec3(p.xyx)*0.1031); p3 += dot(p3, p3.yzx+33.33); return fract((p3.x+p3.y)*p3.z); }
float hash13(vec3 p3){ p3 = fract(p3*0.1031); p3 += dot(p3, p3.zyx+31.32); return fract((p3.x+p3.y)*p3.z); }
float noise(vec2 p){ vec2 i=floor(p), f=fract(p); f=f*f*(3.0-2.0*f);
    float a=hash12(i), b=hash12(i+vec2(1,0)), c=hash12(i+vec2(0,1)), d=hash12(i+vec2(1,1));
    return mix(mix(a,b,f.x), mix(c,d,f.x), f.y); }
float fbm(vec2 p){ float s=0.0, a=0.5; for(int i=0;i<5;i++){ s += a*noise(p); p *= 2.03; a *= 0.5; } return s; }
void main(){
    vec2 ndc = vUV*2.0 - 1.0;
    vec4 a = uInvViewProj * vec4(ndc, -1.0, 1.0);
    vec4 b = uInvViewProj * vec4(ndc, 1.0, 1.0);
    vec3 d = normalize(b.xyz/b.w - a.xyz/a.w);
    float t = clamp(d.y*1.4, 0.0, 1.0);
    vec3 c = mix(uSkyHorizon, uSkyTop, pow(t, 0.6));
    if (d.y < 0.0) c = uFogColor;
    float sd = max(dot(d, uSunDir), 0.0);
    c += uSunColor * (pow(sd, 8.0)*0.25 + pow(sd, 60.0)*0.4);
    c += uSunColor * smoothstep(0.9993, 0.9997, sd) * 12.0;
    float md = max(dot(d, uMoonDir), 0.0);
    c += vec3(0.8,0.85,1.0) * smoothstep(0.9990, 0.9994, md) * 2.0 * uNight;
    if (d.y > 0.0) {
        vec3 sp = floor(d*420.0);
        float st = step(0.9965, hash13(sp));
        c += vec3(st) * uNight * (1.0 - uCloud) * (0.6 + 0.4*sin(uTime*3.0 + sp.x));
        vec2 uv = d.xz / (d.y + 0.08) * 0.9 + vec2(uTime*0.004, uTime*0.002);
        float n = fbm(uv*1.4);
        float cov = mix(0.62, 0.30, uCloud);
        float dens = smoothstep(cov, cov + 0.25, n) * smoothstep(0.0, 0.15, d.y);
        vec3 cloudLit = mix(vec3(0.9,0.92,0.95), uSunColor*0.9 + uSkyHorizon*0.4, 0.5);
        cloudLit = mix(cloudLit, uSkyHorizon*0.55, uNight*0.85);
        cloudLit = mix(cloudLit, vec3(0.32,0.34,0.38)*(1.0-uNight*0.7), uCloud*0.75);
        cloudLit += uSunColor * pow(sd, 6.0) * 0.6 * (1.0 - uCloud);
        c = mix(c, cloudLit, dens*0.92);
    }
    c += vec3(0.7,0.75,1.0) * uLightning * 1.5;
    oColor = vec4(c, 1.0);
    oMat = vec4(0.0);
}
)GLSL";

static const char* kSsaoFS = R"GLSL(
#version 330 core
in vec2 vUV; out vec4 oColor;
uniform sampler2D uDepth;
uniform mat4 uProj;
uniform mat4 uInvProj;
vec3 viewPos(vec2 uv){ float d = texture(uDepth, uv).r*2.0-1.0; vec4 p = uInvProj*vec4(uv*2.0-1.0, d, 1.0); return p.xyz/p.w; }
float hash(vec2 p){ vec3 p3 = fract(vec3(p.xyx)*0.1031); p3 += dot(p3, p3.yzx+33.33); return fract((p3.x+p3.y)*p3.z); }
void main(){
    if (texture(uDepth, vUV).r >= 0.99999) { oColor = vec4(1.0); return; }
    vec3 P = viewPos(vUV);
    vec3 N = normalize(cross(dFdx(P), dFdy(P)));
    float a = hash(gl_FragCoord.xy) * 6.2831853;
    vec3 rv = vec3(cos(a), sin(a), 0.0);
    vec3 T = normalize(rv - N*dot(rv, N));
    vec3 B = cross(N, T);
    float radius = clamp(-P.z * 0.035, 0.35, 2.2);
    float occ = 0.0;
    for (int i = 0; i < 12; i++) {
        float fi = float(i);
        vec3 k = normalize(vec3(hash(vec2(fi, 1.3))*2.0-1.0, hash(vec2(fi, 7.1))*2.0-1.0, hash(vec2(fi, 3.7))*0.9+0.1));
        float sc = (fi + 1.0) / 12.0;
        k *= mix(0.15, 1.0, sc*sc);
        vec3 S = P + (T*k.x + B*k.y + N*k.z) * radius;
        vec4 o = uProj * vec4(S, 1.0);
        vec2 suv = o.xy / o.w * 0.5 + 0.5;
        if (suv.x < 0.0 || suv.x > 1.0 || suv.y < 0.0 || suv.y > 1.0) continue;
        float sz = viewPos(suv).z;
        float range = smoothstep(0.0, 1.0, radius / max(abs(P.z - sz), 1e-3));
        occ += (sz >= S.z + 0.03 ? 1.0 : 0.0) * range;
    }
    float ao = 1.0 - occ / 12.0;
    oColor = vec4(ao, ao, ao, 1.0);
}
)GLSL";

static const char* kBrightFS = R"GLSL(
#version 330 core
in vec2 vUV; out vec4 oColor;
uniform sampler2D uTex;
void main(){
    vec3 c = texture(uTex, vUV).rgb;
    float l = max(max(c.r, c.g), c.b);
    oColor = vec4(c * max(l - 0.9, 0.0) / max(l, 1e-4), 1.0);
}
)GLSL";

static const char* kBlurFS = R"GLSL(
#version 330 core
in vec2 vUV; out vec4 oColor;
uniform sampler2D uTex;
uniform vec2 uDir;
void main(){
    vec2 ts = uDir / vec2(textureSize(uTex, 0));
    vec3 c = texture(uTex, vUV).rgb * 0.227;
    c += (texture(uTex, vUV + ts*1.384).rgb + texture(uTex, vUV - ts*1.384).rgb) * 0.316;
    c += (texture(uTex, vUV + ts*3.230).rgb + texture(uTex, vUV - ts*3.230).rgb) * 0.070;
    oColor = vec4(c, 1.0);
}
)GLSL";

static const char* kCompositeFS = R"GLSL(
#version 330 core
in vec2 vUV; out vec4 oColor;
uniform sampler2D uScene;
uniform sampler2D uBloom;
uniform sampler2D uDepth;
uniform float uBloomStr, uExposure, uSat, uTime;
uniform vec2 uSunUV;
uniform float uSunVis;
uniform vec3 uSunCol;
uniform sampler2D uAO;
uniform int uAOOn;
uniform sampler2D uMat;
uniform int uSSROn;
uniform mat4 uProj, uInvProj, uView, uInvVP, uPrevVP;
uniform float uMotionBlur, uDofFocus;
vec3 viewPosAt(vec2 uv){ float d = texture(uDepth, uv).r*2.0-1.0; vec4 p = uInvProj*vec4(uv*2.0-1.0, d, 1.0); return p.xyz/p.w; }
// Screen-space reflections for horizontal surfaces (roads, sidewalks, water): march the reflected
// view ray through the depth buffer and pick up the scene colour where it hits.
vec3 ssr(vec2 uv) {
    vec3 P = viewPosAt(uv);
    vec3 V = normalize(P);
    vec3 N = normalize(mat3(uView) * vec3(sin(P.x*2.7 + uTime*1.7)*0.012, 1.0, cos(P.y*3.1 + uTime*1.3)*0.012));
    vec3 R = reflect(V, N);
    float stepLen = 0.35 + (-P.z) * 0.015;
    vec3 Q = P + R * stepLen;
    for (int i = 0; i < 48; i++) {
        vec4 c = uProj * vec4(Q, 1.0);
        if (c.w <= 0.0) break;
        vec2 suv = c.xy / c.w * 0.5 + 0.5;
        if (suv.x < 0.0 || suv.x > 1.0 || suv.y < 0.0 || suv.y > 1.0) break;
        float rawD = texture(uDepth, suv).r;
        float sz = viewPosAt(suv).z;
        float diff = sz - Q.z;
        if (diff > 0.0 && diff < stepLen * 3.0 && rawD < 0.99999) {
            vec2 e = min(suv, 1.0 - suv);
            float edge = smoothstep(0.0, 0.1, min(e.x, e.y));
            return texture(uScene, suv).rgb * edge * (1.0 - float(i) / 48.0);
        }
        Q += R * stepLen;
        stepLen *= 1.07;
    }
    return vec3(0.0);
}
vec3 aces(vec3 x){ return clamp((x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14), 0.0, 1.0); }
void main(){
    vec2 q0 = vUV - 0.5;
    float ca = dot(q0, q0) * 0.006;
    vec3 c = vec3(texture(uScene, vUV + q0*ca).r, texture(uScene, vUV).g, texture(uScene, vUV - q0*ca).b);
    if (uSSROn == 1) {
        float mask = texture(uMat, vUV).r;
        if (mask > 0.02) c += ssr(vUV) * mask;
    }
    if (uDofFocus > 0.0) {  // cinematic depth of field: blur by circle of confusion
        float z = -viewPosAt(vUV).z;
        float coc = clamp(abs(z - uDofFocus) / max(z, 1.0) * 2.2, 0.0, 1.0);
        if (coc > 0.05) {
            vec2 ts = 1.0 / vec2(textureSize(uScene, 0));
            vec3 acc = c; float wsum = 1.0;
            for (int i = 0; i < 12; i++) {
                float a = float(i) * 2.39996; float r = sqrt(float(i) + 0.5) / 3.5;
                vec2 o = vec2(cos(a), sin(a)) * r * coc * 9.0 * ts;
                acc += texture(uScene, vUV + o).rgb; wsum += 1.0;
            }
            c = acc / wsum;
        }
    }
    if (uMotionBlur > 0.0) {  // camera motion blur from depth + previous frame's view-projection
        float d = texture(uDepth, vUV).r;
        vec4 wp = uInvVP * vec4(vUV*2.0-1.0, d*2.0-1.0, 1.0); wp /= wp.w;
        vec4 pp = uPrevVP * wp;
        vec2 vel = (vUV - (pp.xy / pp.w * 0.5 + 0.5)) * uMotionBlur;
        float vl = length(vel);
        if (vl > 0.04) vel *= 0.04 / vl;
        if (vl > 0.0008) {
            vec3 acc = c;
            for (int i = 1; i < 8; i++) acc += texture(uScene, vUV - vel * (float(i) / 7.0)).rgb;
            c = acc / 8.0;
        }
    }
    if (uAOOn == 1) {
        vec2 ts = 1.0 / vec2(textureSize(uAO, 0));
        float ao = texture(uAO, vUV).r * 0.4;
        ao += (texture(uAO, vUV + vec2(ts.x, ts.y)).r + texture(uAO, vUV + vec2(-ts.x, ts.y)).r +
               texture(uAO, vUV + vec2(ts.x, -ts.y)).r + texture(uAO, vUV + vec2(-ts.x, -ts.y)).r) * 0.15;
        c *= mix(1.0, ao, 0.85);
    }
    c += texture(uBloom, vUV).rgb * uBloomStr;
    if (uSunVis > 0.001) {  // screen-space light shafts: march towards the sun through sky pixels
        vec2 dlt = (uSunUV - vUV) / 40.0;
        vec2 uv = vUV;
        float illum = 0.0, decay = 1.0;
        float jitter = fract(sin(dot(vUV, vec2(12.9898,78.233)))*43758.5453);
        uv += dlt * jitter;
        for (int i = 0; i < 40; i++) {
            uv += dlt;
            float sky = step(0.99999, texture(uDepth, clamp(uv, 0.001, 0.999)).r);
            illum += sky * decay;
            decay *= 0.965;
        }
        float fall = 1.0 - clamp(length(uSunUV - vUV) * 1.1, 0.0, 1.0);
        c += uSunCol * illum / 40.0 * uSunVis * fall * 0.5;
    }
    c *= uExposure;
    c = aces(c);
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = mix(vec3(l), c, uSat);
    c += vec3(-0.015, 0.005, 0.025) * (1.0 - l) + vec3(0.03, 0.012, -0.02) * l;  // teal shadows, warm highlights
    c = clamp(c, 0.0, 1.0);
    c = c*c*(3.0 - 2.0*c) * 0.25 + c * 0.75;  // gentle S-curve contrast
    c = pow(c, vec3(1.0/2.2));
    vec2 q = vUV - 0.5;
    c *= 1.0 - dot(q, q)*0.45;
    float n = fract(sin(dot(vUV*1000.0 + uTime, vec2(12.9898,78.233)))*43758.5453);
    c += (n - 0.5) / 255.0;
    oColor = vec4(c, 1.0);
}
)GLSL";

static const char* k2DVS = R"GLSL(
#version 330 core
layout(location=0) in vec2 aPos;
layout(location=1) in vec2 aUV;
layout(location=2) in vec4 aCol;
uniform vec2 uScreen;
out vec2 vUV; out vec4 vCol;
void main(){
    vUV = aUV; vCol = aCol;
    gl_Position = vec4(aPos.x/uScreen.x*2.0 - 1.0, 1.0 - aPos.y/uScreen.y*2.0, 0.0, 1.0);
}
)GLSL";

static const char* k2DFS = R"GLSL(
#version 330 core
in vec2 vUV; in vec4 vCol; out vec4 oColor;
uniform sampler2D uFont;
void main(){
    float a = texture(uFont, vUV).r;
    oColor = vec4(vCol.rgb, vCol.a * a);
}
)GLSL";

}  // namespace shaders
}  // namespace tw
