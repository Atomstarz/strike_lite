#include "Engine/Renderer.h"
#include <algorithm>
#include <cmath>
#include "raylib.h"
#include "rlgl.h"
#include "Engine/Culling.h"

// ---------------------------------------------------------------------------------------------
// Шейдер освещения:
//  uMat 0..4, 15 — уровень и боты (без изменений).
//  uMat 20..26   — локальные (UV-привязанные) текстуры и блики для оружия от первого лица:
//    20 воронёная/шлифованная сталь, 21 дерево с волокнами, 22 тактический полимер,
//    23 карбон 2x2 Twill, 24 Doppler Sapphire/Black Pearl + дамаск, 25 полированный хром/кромка, 26 вспышка.
// ---------------------------------------------------------------------------------------------
static const char* kVS = R"GLSL(
#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec4 vertexColor;
uniform mat4 mvp;
out vec3 fragPos;
out vec2 fragTexCoord;
out vec4 fragColor;
void main() {
    fragPos = vertexPosition;
    fragTexCoord = vertexTexCoord;
    fragColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)GLSL";

static const char* kFS = R"GLSL(
#version 330
in vec3 fragPos;
in vec2 fragTexCoord;
in vec4 fragColor;
uniform vec3 viewPos;
uniform vec3 sunDir;
uniform vec3 fogColor;
uniform vec2 fogRange;
uniform int uMat;
uniform int uDetail;
out vec4 finalColor;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123); }

float vnoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash(i);
    float b = hash(i + vec2(1.0, 0.0));
    float c = hash(i + vec2(0.0, 1.0));
    float d = hash(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm(vec2 p) {
    float v = 0.0;
    float a = 0.5;
    mat2 rot = mat2(1.6, 1.2, -1.2, 1.6);
    for (int i = 0; i < 4; ++i) {
        v += a * vnoise(p);
        p = rot * p;
        a *= 0.5;
    }
    return v;
}

void main() {
    vec3 rawN = cross(dFdx(fragPos), dFdy(fragPos));
    float nLen = length(rawN);
    vec3 n = (nLen > 1e-7) ? (rawN / nLen) : vec3(0.0, 1.0, 0.0);
    int mid = uMat;
    vec3 base = fragColor.rgb;

    // ===== Материалы оружия (локальные UV — текстура закреплена на деталях) =====
    if (mid >= 20) {
        if (mid == 26) {
            finalColor = vec4(clamp(base * 1.35, 0.0, 1.0), 1.0);
            return;
        }
        vec3 V = normalize(viewPos - fragPos);
        if (dot(n, V) < 0.0) n = -n;
        vec2 uv = fragTexCoord;

        vec3 albedo = base;
        float specStr = 0.40;
        float shininess = 32.0;
        float fresnelStr = 0.22;
        float metalness = 0.35;

        if (mid == 20) {
            // Шлифованная оружейная сталь (затвор, ресивер, ствол)
            float brush = vnoise(vec2(uv.x * 52.0, uv.y * 7.0));
            float micro = vnoise(uv * 28.0);
            float patina = fbm(uv * 3.2);
            albedo = base * (0.78 + 0.26 * brush + 0.10 * micro) * (0.88 + 0.22 * patina);
            specStr = 0.88;
            shininess = 58.0;
            fresnelStr = 0.44;
            metalness = 0.80;
        } else if (mid == 21) {
            // Оружейное дерево с лаком и продольными волокнами (AK-47, Mosin)
            float warp = fbm(uv * vec2(2.4, 5.5));
            float rings = 0.5 + 0.5 * sin(uv.x * 20.0 + warp * 7.2);
            float grain = pow(rings, 1.55);
            float pores = vnoise(vec2(uv.x * 76.0, uv.y * 12.0));
            albedo = mix(base * 0.52, base * 1.24, grain) * (0.90 + 0.15 * pores);
            specStr = 0.30;
            shininess = 28.0;
            fresnelStr = 0.15;
            metalness = 0.08;
        } else if (mid == 22) {
            // Тактический полимер с рифлёной насечкой (M4, пистолет, накладки)
            float chk = abs(sin(uv.x * 64.0) * sin(uv.y * 64.0));
            float speck = vnoise(uv * 48.0);
            albedo = base * (0.78 + 0.24 * chk) * (0.92 + 0.14 * speck);
            specStr = 0.24;
            shininess = 22.0;
            fresnelStr = 0.12;
            metalness = 0.10;
        } else if (mid == 23) {
            // Карбон 2x2 Twill (рукоять керамбита)
            vec2 c = uv * 26.0;
            float diag = mod(floor(c.x) + floor(c.y), 4.0);
            float weave = step(2.0, diag);
            float fx = 0.60 + 0.40 * sin(fract(c.x) * 3.14159265);
            float fy = 0.60 + 0.40 * sin(fract(c.y) * 3.14159265);
            float fiber = mix(fx, fy, weave);
            albedo = base * fiber * (0.76 + 0.44 * weave);
            specStr = mix(0.45, 0.88, weave);
            shininess = 48.0;
            fresnelStr = 0.34;
            metalness = 0.36;
        } else if (mid == 24) {
            // Керамбит: Doppler Sapphire / Black Pearl + дамасские разводы
            float w1 = fbm(uv * 2.6 + vec2(0.2, 1.1));
            float w2 = fbm(uv * 4.8 + vec2(w1 * 2.1, -w1 * 1.7));
            float swirl = 0.5 + 0.5 * sin(uv.x * 8.5 + w1 * 6.5 + w2 * 3.2);
            float damascus = 0.5 + 0.5 * sin((uv.x * 20.0 - uv.y * 14.0) + w2 * 5.0);
            float ndv = clamp(dot(n, V), 0.0, 1.0);
            float irid = pow(1.0 - ndv, 2.0);
            vec3 cObs   = vec3(0.06, 0.05, 0.16);
            vec3 cSapph = vec3(0.10, 0.28, 0.86);
            vec3 cAmeth = vec3(0.54, 0.14, 0.78);
            vec3 cPearl = vec3(0.18, 0.82, 0.96);
            vec3 dop = mix(cObs, cSapph, smoothstep(0.15, 0.65, swirl));
            dop = mix(dop, cAmeth, smoothstep(0.50, 0.88, w2) * 0.78);
            dop = mix(dop, cPearl, irid * 0.58);
            albedo = dop * (0.84 + 0.28 * damascus);
            specStr = 1.30;
            shininess = 96.0;
            fresnelStr = 0.76;
            metalness = 0.90;
        } else if (mid == 25) {
            // Полированный хром / заточенная кромка / титановые винты
            vec3 R = reflect(-V, n);
            vec3 env = mix(vec3(0.28, 0.31, 0.38), vec3(0.90, 0.95, 1.0), clamp(R.y * 0.5 + 0.5, 0.0, 1.0));
            float streak = 0.92 + 0.12 * vnoise(vec2(uv.x * 58.0, uv.y * 8.0));
            albedo = mix(base, env, 0.46) * streak;
            specStr = 1.45;
            shininess = 128.0;
            fresnelStr = 0.82;
            metalness = 0.95;
        }

        vec3 L1 = normalize(-sunDir);
        vec3 L2 = normalize(V + vec3(0.35, 0.65, 0.15));
        float ndl1 = max(dot(n, L1), 0.0);
        float ndl2 = max(dot(n, L2), 0.0);
        vec3 h1v = L1 + V;
        vec3 h2v = L2 + V;
        vec3 H1 = (length(h1v) > 1e-4) ? normalize(h1v) : n;
        vec3 H2 = (length(h2v) > 1e-4) ? normalize(h2v) : n;
        float sp1 = pow(max(dot(n, H1), 0.0), shininess);
        float sp2 = pow(max(dot(n, H2), 0.0), shininess * 0.65);

        vec3 sky = mix(vec3(0.32, 0.35, 0.42), vec3(0.76, 0.83, 0.94), n.y * 0.5 + 0.5);
        vec3 diff = albedo * (sky * 0.72 + vec3(1.0, 0.95, 0.86) * ndl1 * 0.52 + vec3(0.75, 0.84, 0.96) * ndl2 * 0.34);

        vec3 specTint = mix(vec3(1.0), clamp(albedo * 1.65 + vec3(0.15), 0.0, 1.0), metalness);
        vec3 spec = specTint * (sp1 * 0.85 + sp2 * 0.55) * specStr;

        float fres = pow(1.0 - clamp(dot(n, V), 0.0, 1.0), 3.0);
        vec3 rim = mix(vec3(0.70, 0.80, 0.95), specTint, 0.5) * fres * fresnelStr;

        vec3 col = diff + spec + rim;
        col = col / (col + vec3(0.12)) * 1.12;
        finalColor = vec4(pow(clamp(col, 0.0, 1.0), vec3(0.95)), 1.0);
        return;
    }

    // ===== Карта и боты (прежние текстуры без изменений) =====
    bool top = n.y > 0.8;
    float detail = 1.0;
    if (uDetail == 0) {
        // низкое качество: без процедурных узоров
    } else if (mid == 0) {
        vec2 g = fract(fragPos.xz / 2.0);
        float seam = step(g.x, 0.018) + step(g.y, 0.018);
        detail = 1.0 - 0.20 * clamp(seam, 0.0, 1.0);
        detail *= 0.93 + 0.09 * hash(floor(fragPos.xz / 2.0));
    } else if (mid == 1 || mid == 4) {
        if (!top) {
            float seam = step(fract(fragPos.y / 1.2), 0.025);
            detail = (1.0 - 0.15 * seam) * mix(0.78, 1.0, smoothstep(0.0, 1.4, fragPos.y));
        }
        detail *= 0.95 + 0.07 * hash(floor(fragPos.xz * 3.0 + fragPos.y * 3.0));
    } else if (mid == 2) {
        if (!top) detail = 1.0 - 0.22 * step(fract(fragPos.y * 4.0), 0.07);
        else detail = 1.0 - 0.16 * step(fract((fragPos.x + fragPos.z) * 3.0), 0.06);
        detail *= 0.94 + 0.12 * hash(vec2(floor(fragPos.y * 4.0), floor((fragPos.x + fragPos.z) * 2.0)));
    } else if (mid == 3) {
        if (!top) detail = 1.0 - 0.20 * step(fract((fragPos.x + fragPos.z) * 2.5), 0.10);
        detail *= 0.96 + 0.06 * hash(floor(fragPos.xz * 8.0));
    }
    float ndl = max(dot(n, -normalize(sunDir)), 0.0);
    vec3 sky = mix(vec3(0.33, 0.36, 0.43), vec3(0.64, 0.72, 0.84), n.y * 0.5 + 0.5);
    float ao = 1.0;
    if (n.y < 0.5) ao = mix(0.70, 1.0, smoothstep(0.0, 1.7, fragPos.y));
    vec3 lit = base * (sky * 0.80 + vec3(1.0, 0.93, 0.80) * ndl * 0.60) * ao * detail;
    float dist = length(fragPos - viewPos);
    float f = clamp((dist - fogRange.x) / (fogRange.y - fogRange.x), 0.0, 1.0);
    lit = mix(lit, fogColor, f * f * 0.80);
    finalColor = vec4(pow(lit, vec3(0.95)), 1.0);
}
)GLSL";

struct Renderer::Impl {
    struct Slot { bool has = false; Model model{}; Texture2D tex{}; bool hasTex = false; };
    std::vector<Slot> slots;
    Shader shader{};
    bool useShader = false;
    int locView = -1, locMat = -1, locDetail = -1;
    int quality = 2, appliedDetail = -1;
    mutable culling::ViewCone cone;
    mutable long vertsLastFrame = 0;
};

static Vector3 V(const glm::vec3& v) { return {v.x, v.y, v.z}; }
static Color C(int r, int g, int b) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }

static const Color kSkyTop{86, 124, 184, 255}, kSkyHorizon{178, 202, 226, 255};

Renderer::Renderer() : impl_(new Impl) {
    impl_->shader = LoadShaderFromMemory(kVS, kFS);
    Shader& sh = impl_->shader;
    impl_->locView = GetShaderLocation(sh, "viewPos");
    impl_->locMat = GetShaderLocation(sh, "uMat");
    impl_->locDetail = GetShaderLocation(sh, "uDetail");
    int locFog = GetShaderLocation(sh, "fogRange");
    impl_->useShader = sh.id != 0 && sh.id != rlGetShaderIdDefault() && impl_->locMat >= 0 && locFog >= 0 && impl_->locView >= 0;
    if (impl_->useShader) {
        float sun[3] = {-0.42f, -0.80f, -0.43f}, fog[3] = {178.f / 255.f, 202.f / 255.f, 226.f / 255.f}, range[2] = {22.f, 78.f};
        SetShaderValue(sh, GetShaderLocation(sh, "sunDir"), sun, SHADER_UNIFORM_VEC3);
        SetShaderValue(sh, GetShaderLocation(sh, "fogColor"), fog, SHADER_UNIFORM_VEC3);
        SetShaderValue(sh, GetShaderLocation(sh, "fogRange"), range, SHADER_UNIFORM_VEC2);
        TraceLog(LOG_INFO, "RENDER: lighting shader enabled");
    } else {
        TraceLog(LOG_WARNING, "RENDER: lighting shader did not compile - using flat colors");
    }
}

Renderer::~Renderer() {
    for (auto& s : impl_->slots) {
        if (s.hasTex) UnloadTexture(s.tex);
        if (s.has) UnloadModel(s.model);
    }
    if (impl_->useShader) UnloadShader(impl_->shader);
    delete impl_;
}

void Renderer::setQuality(int q) {
    q = std::clamp(q, 0, 2);
    impl_->quality = q;
    int detail = q == 0 ? 0 : 1;
    if (impl_->useShader && impl_->locDetail >= 0 && impl_->appliedDetail != detail) {
        SetShaderValue(impl_->shader, impl_->locDetail, &detail, SHADER_UNIFORM_INT);
        impl_->appliedDetail = detail;
    }
}
long Renderer::vertsLastFrame() const { return impl_->vertsLastFrame; }

void Renderer::loadWeapons(const std::vector<WeaponDef>& defs) {
    for (const auto& d : defs) {
        Impl::Slot s;
        if (!d.model.empty() && FileExists(d.model.c_str())) {
            s.model = LoadModel(d.model.c_str());
            s.has = s.model.meshCount > 0;
            if (s.has && !d.texture.empty() && FileExists(d.texture.c_str()) && s.model.materialCount > 0) {
                s.tex = LoadTexture(d.texture.c_str());
                SetMaterialTexture(&s.model.materials[0], MATERIAL_MAP_DIFFUSE, s.tex);
                s.hasTex = true;
            }
        }
        impl_->slots.push_back(s);
    }
}

// ---------- Скруглённый параллелепипед с локальными UV для процедурных материалов ----------
static void bevelBox(const AABB& bb, float bevel, Color col, float uvScale = 6.f, float uvOffX = 0.f, float uvOffY = 0.f) {
    float lo[3] = {bb.min.x, bb.min.y, bb.min.z}, hi[3] = {bb.max.x, bb.max.y, bb.max.z};
    float minDim = std::min({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]});
    float b = bevel <= 0.f ? 0.f : std::min(bevel, minDim * 0.45f);
    float P[3][2], I[3][2];
    for (int k = 0; k < 3; ++k) { P[k][0] = lo[k]; P[k][1] = hi[k]; I[k][0] = lo[k] + b; I[k][1] = hi[k] - b; }
    if (rlCheckRenderBatchLimit(4 * 26)) rlDrawRenderBatchActive();
    const bool simple = (b <= 0.f);
    rlBegin(RL_QUADS);
    rlColor4ub(col.r, col.g, col.b, col.a);
    auto vtxUV = [&](float x, float y, float z, float u, float v) {
        rlTexCoord2f(u * uvScale + uvOffX, v * uvScale + uvOffY);
        rlVertex3f(x, y, z);
    };
    // Грани (для оси X (бока ствола): u = z, v = y; для Y: u = z, v = x; для Z: u = x, v = y)
    for (int k = 0; k < 3; ++k) {
        int a = (k + 1) % 3, c = (k + 2) % 3;
        for (int sd = 0; sd < 2; ++sd) {
            float v[4][3];
            for (int q = 0; q < 4; ++q) {
                v[q][k] = P[k][sd];
                v[q][a] = I[a][(q == 1 || q == 2) ? 1 : 0];
                v[q][c] = I[c][(q >= 2) ? 1 : 0];
            }
            for (int q = 0; q < 4; ++q) {
                float u = (k == 0) ? v[q][2] : ((k == 1) ? v[q][2] : v[q][0]);
                float w = (k == 0) ? v[q][1] : ((k == 1) ? v[q][0] : v[q][1]);
                vtxUV(v[q][0], v[q][1], v[q][2], u, w);
            }
        }
    }
    for (int k = 0; k < 3 && !simple; ++k) {
        int a = (k + 1) % 3, c = (k + 2) % 3;
        for (int sa = 0; sa < 2; ++sa)
            for (int sc = 0; sc < 2; ++sc) {
                float v[4][3];
                for (int q = 0; q < 4; ++q) {
                    bool far = (q >= 2);
                    v[q][k] = I[k][far ? 1 : 0];
                    if (q == 0 || q == 3) { v[q][a] = P[a][sa]; v[q][c] = I[c][sc]; }
                    else { v[q][a] = I[a][sa]; v[q][c] = P[c][sc]; }
                }
                for (int q = 0; q < 4; ++q)
                    vtxUV(v[q][0], v[q][1], v[q][2], v[q][k], v[q][a] + v[q][c]);
            }
    }
    for (int sx = 0; sx < 2 && !simple; ++sx) for (int sy = 0; sy < 2; ++sy) for (int sz = 0; sz < 2; ++sz) {
        vtxUV(P[0][sx], I[1][sy], I[2][sz], I[2][sz], I[1][sy]);
        vtxUV(I[0][sx], P[1][sy], I[2][sz], I[2][sz], P[1][sy]);
        vtxUV(I[0][sx], I[1][sy], P[2][sz], P[2][sz], I[1][sy]);
        vtxUV(I[0][sx], I[1][sy], P[2][sz], P[2][sz], I[1][sy]);
    }
    rlEnd();
}

static float bevelFor(Mat m) {
    switch (m) {
    case Mat::Concrete: return 0.10f;
    case Mat::Plaster: return 0.08f;
    case Mat::Wood: return 0.06f;
    case Mat::Metal: return 0.05f;
    default: return 0.f;
    }
}

static Camera3D makeCam(const Player& p, float fov) {
    Camera3D cam = {};
    cam.position = V(p.eyePos());
    cam.target = V(p.eyePos() + p.aimDir());
    cam.up = {0.f, 1.f, 0.f};
    cam.fovy = fov;
    cam.projection = CAMERA_PERSPECTIVE;
    return cam;
}

bool Renderer::project(const Player& p, const glm::vec3& w, float& sx, float& sy) const {
    if (glm::dot(w - p.eyePos(), p.aimDir()) <= 0.1f) return false;
    Vector2 v = GetWorldToScreen(V(w), makeCam(p, fov_));
    sx = v.x; sy = v.y;
    return true;
}

void Renderer::drawWorld(const Player& p, const Level& lv, const std::vector<Enemy>& enemies,
                         const std::vector<Tracer>& tracers, const std::vector<Particle>& particles, const SceneInfo& info) const {
    const int W = GetScreenWidth(), H = GetScreenHeight();
    float hy = H * 0.5f + std::tan(p.viewPitch()) / std::tan(fov_ * 0.5f * 0.0174533f) * H * 0.5f;
    hy = std::clamp(hy, 0.f, (float)H);
    auto C3 = [](const glm::vec3& v) { return Color{(unsigned char)(v.x * 255.f), (unsigned char)(v.y * 255.f), (unsigned char)(v.z * 255.f), 255}; };
    const Color skyTop = C3(lv.atm.skyTop), skyHorizon = C3(lv.atm.fog);
    DrawRectangleGradientV(0, 0, W, (int)hy + 1, skyTop, skyHorizon);
    DrawRectangle(0, (int)hy, W, H - (int)hy, skyHorizon);

    Camera3D cam = makeCam(p, fov_);
    impl_->cone = culling::makeViewCone(p.eyePos(), p.aimDir(), fov_, (float)W / (float)H);
    float wallDist = 1.f;
    lv.raycast(p.eyePos(), p.aimDir(), 1.f, wallDist);

    Shader& sh = impl_->shader;
    const bool lit = impl_->useShader;
    if (lit) {
        float vp[3] = {cam.position.x, cam.position.y, cam.position.z}; SetShaderValue(sh, impl_->locView, vp, SHADER_UNIFORM_VEC3);
        SetShaderValue(sh, GetShaderLocation(sh, "sunDir"), &lv.atm.sun.x, SHADER_UNIFORM_VEC3);       // свет, туман и небо — у каждой карты свои
        SetShaderValue(sh, GetShaderLocation(sh, "fogColor"), &lv.atm.fog.x, SHADER_UNIFORM_VEC3);
        SetShaderValue(sh, GetShaderLocation(sh, "fogRange"), &lv.atm.fogRange.x, SHADER_UNIFORM_VEC2);
    }

    BeginMode3D(cam);
    if (lit) BeginShaderMode(sh);
    drawLevel(lv, info);
    setMaterial(15);
    for (const auto& e : enemies) drawEnemySolid(e, info);
    if (lit) EndShaderMode();

    auto zone = [&](const Zone& z, Color c) {
        DrawCylinder({z.pos.x, 0.0f, z.pos.z}, z.radius, z.radius, 0.04f, 40, Fade(c, 0.28f));
        DrawCylinderWires({z.pos.x, 0.0f, z.pos.z}, z.radius, z.radius, 0.04f, 40, c);
    };
    if (info.mode == 0) { zone(lv.siteA, Color{255, 200, 40, 255}); zone(lv.siteB, Color{255, 200, 40, 255}); }
    else if (info.mode == 1) zone(lv.pushZone, Color{60, 200, 255, 255});
    for (const auto& e : enemies) drawEnemyOverlay(e, info);
    if (info.bombPlanted) {
        bool on = std::fmod(GetTime(), 0.5) < 0.25;
        DrawCube({info.bombPos.x, 0.15f, info.bombPos.z}, 0.5f, 0.3f, 0.35f, on ? Color{255, 40, 40, 255} : Color{110, 20, 20, 255});
        DrawCubeWires({info.bombPos.x, 0.15f, info.bombPos.z}, 0.5f, 0.3f, 0.35f, WHITE);
    }
    if (info.bombDropped) {
        DrawCube({info.bombPos.x, 0.12f, info.bombPos.z}, 0.45f, 0.24f, 0.3f, Color{255, 200, 40, 255});
        DrawCubeWires({info.bombPos.x, 0.12f, info.bombPos.z}, 0.45f, 0.24f, 0.3f, BLACK);
    }
    for (const auto& t : tracers)
        DrawLine3D(V(t.from), V(t.to), t.enemy ? Color{255, 90, 60, 255} : Color{255, 236, 140, 255});
    for (const auto& q : particles) {
        float a = std::clamp(q.life / q.maxLife, 0.f, 1.f);
        DrawCube(V(q.pos), q.size, q.size, q.size, Color{(unsigned char)q.color.x, (unsigned char)q.color.y, (unsigned char)q.color.z, (unsigned char)(255 * a)});
    }

    if (lit) { BeginShaderMode(sh); setMaterial(15); }
    drawViewmodel(p, wallDist, info.scopeAmt);
    if (lit) { setMaterial(15); EndShaderMode(); }
    EndMode3D();
}

void Renderer::setMaterial(int id) const {
    if (!impl_->useShader) return;
    rlDrawRenderBatchActive();
    SetShaderValue(impl_->shader, impl_->locMat, &id, SHADER_UNIFORM_INT);
}

void Renderer::drawLevel(const Level& lv, const SceneInfo& info) const {
    auto setMat = [this](int id) { setMaterial(id); };
    const float lodDist = impl_->quality == 0 ? 10.f : (impl_->quality == 1 ? 18.f : 30.f);
    impl_->vertsLastFrame = 0;
    rlDisableBackfaceCulling();
    setMat(0);
    {
        float e = Level::kHalfSize + 1.f;
        rlBegin(RL_QUADS);
        rlColor4ub(76, 82, 92, 255);
        rlVertex3f(-e, 0.f, -e); rlVertex3f(-e, 0.f, e); rlVertex3f(e, 0.f, e); rlVertex3f(e, 0.f, -e);
        rlEnd();
    }
    const auto& bx = lv.boxes();
    for (int m = 1; m <= 4; ++m) {
        setMat(m);
        for (size_t i = 0; i < bx.size(); ++i) {
            const LevelBox& b = bx[i];
            if ((int)b.mat != m) continue;
            int lod = culling::boxLod(impl_->cone, b.box, lodDist, 90.f);
            if (lod == 0) continue;
            float hv = 0.94f + 0.12f * (float)((i * 2654435761u >> 8) & 255) / 255.f;
            Color col{(unsigned char)std::min(255.f, b.color.r * hv), (unsigned char)std::min(255.f, b.color.g * hv),
                      (unsigned char)std::min(255.f, b.color.b * hv), 255};
            bevelBox(b.box, lod == 2 ? bevelFor(b.mat) : 0.f, col);
            impl_->vertsLastFrame += lod == 2 ? 104 : 24;
        }
    }
    setMat(15);
    if (info.mode == 2) {
        AABB cb = lv.coreBox();
        float f = std::clamp(info.coreFrac, 0.f, 1.f);
        AABB big{{cb.min.x - 0.06f, cb.min.y, cb.min.z - 0.06f}, {cb.max.x + 0.06f, cb.max.y + 0.06f, cb.max.z + 0.06f}};
        bevelBox(big, 0.16f, Color{(unsigned char)(255 * (1.f - f)), (unsigned char)(220 * f + 30), 70, 255});
    }
    rlEnableBackfaceCulling();
}

static void capsuleSolid(Vector3 a, Vector3 b, float r, int slices, Color c) {
    DrawCylinder(a, r, r, b.y - a.y, slices, c);
    DrawSphereEx(a, r, slices / 2, slices, c);
    DrawSphereEx(b, r, slices / 2, slices, c);
}
static void capsuleWires(Vector3 a, Vector3 b, float r, int slices, Color c) {
    DrawCylinderWires(a, r, r, b.y - a.y, slices, c);
    DrawSphereWires(a, r, slices / 2, slices, c);
    DrawSphereWires(b, r, slices / 2, slices, c);
}
static Color teamColor(const Enemy& e, const SceneInfo& info) {
    static const Color enemyPal[4] = {{255, 60, 48, 255}, {255, 146, 28, 255}, {235, 66, 235, 255}, {255, 235, 48, 255}};
    return e.team == info.playerTeam ? Color{64, 172, 255, 255} : enemyPal[std::clamp(info.enemyColor, 0, 3)];
}

void Renderer::drawEnemySolid(const Enemy& e, const SceneInfo& info) const {
    Color base = teamColor(e, info);
    if (!e.alive()) {
        Color d{(unsigned char)(base.r * 0.38f), (unsigned char)(base.g * 0.38f), (unsigned char)(base.b * 0.38f), 255};
        rlPushMatrix();
        rlTranslatef(e.pos.x, 0.3f, e.pos.z);
        rlRotatef(90.f, 0.f, 0.f, 1.f);
        capsuleSolid({0.f, -0.55f, 0.f}, {0.f, 0.55f, 0.f}, 0.3f, 10, d);
        rlPopMatrix();
        return;
    }
    Color body = e.hitFlash > 0.f ? Color{255, 255, 255, 255} : (e.state == Enemy::State::Attack ? Color{(unsigned char)std::min(255, base.r + 10), base.g, base.b, 255} : base);
    capsuleSolid({e.pos.x, e.pos.y + 0.35f, e.pos.z}, {e.pos.x, e.pos.y + 1.1f, e.pos.z}, 0.35f, impl_->quality == 0 ? 8 : 12, body);
    DrawSphereEx({e.pos.x, e.pos.y + 1.65f, e.pos.z}, 0.2f, 10, 10, Color{238, 204, 166, 255});
    rlPushMatrix();
    rlTranslatef(e.pos.x, e.pos.y, e.pos.z);
    rlRotatef(-e.yaw * 57.29578f, 0.f, 1.f, 0.f);
    bevelBox(AABB{{0.2f, 1.04f, -0.75f}, {0.3f, 1.16f, -0.05f}}, 0.03f, e.rifle ? Color{36, 36, 40, 255} : Color{74, 74, 80, 255});
    if (e.flash > 0.f) bevelBox(AABB{{0.17f, 1.02f, -1.0f}, {0.33f, 1.18f, -0.82f}}, 0.04f, Color{255, 226, 110, 255});
    rlPopMatrix();
}

void Renderer::drawEnemyOverlay(const Enemy& e, const SceneInfo& info) const {
    if (!e.alive()) return;
    bool ally = e.team == info.playerTeam;
    Color wire = ally ? Color{210, 238, 255, 255} : WHITE;
    DrawCylinder({e.pos.x, 0.012f, e.pos.z}, 0.5f, 0.5f, 0.004f, 18, Color{0, 0, 0, 80});
    capsuleWires({e.pos.x, e.pos.y + 0.35f, e.pos.z}, {e.pos.x, e.pos.y + 1.1f, e.pos.z}, 0.37f, 8, Fade(wire, 0.85f));
    DrawSphereWires({e.pos.x, e.pos.y + 1.65f, e.pos.z}, 0.22f, 6, 6, Fade(wire, 0.85f));
}

// ---------- Модели оружия с текстурными материалами и CS2-анимациями ----------
struct ViewAnim {
    float equip = 1.f;
    float reload = 0.f;
    bool reloading = false;
    float inspect = 0.f;
    bool inspecting = false;
    float trickSpin = 0.f;
    bool trickSpinning = false;
    float sinceShot = 10.f;
};

static float smooth01(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}
static float seg01(float t, float a, float b) {
    return smooth01((t - a) / std::max(1e-4f, b - a));
}
static float bell01(float t, float a, float b) {
    if (t <= a || t >= b) return 0.f;
    return std::sin((t - a) / (b - a) * 3.14159265f);
}

static void box(float x, float y, float z, float sx, float sy, float sz, Color c, float uvScale = 6.f) {
    bevelBox(AABB{{x - sx / 2, y - sy / 2, z - sz / 2}, {x + sx / 2, y + sy / 2, z + sz / 2}},
             std::min({sx, sy, sz}) * 0.22f, c, uvScale);
}
static void tilted(float x, float y, float z, float ax, float sx, float sy, float sz, Color c, float uvScale = 6.f) {
    rlPushMatrix();
    rlTranslatef(x, y, z);
    rlRotatef(ax, 1.f, 0.f, 0.f);
    bevelBox(AABB{{-sx / 2, -sy / 2, -sz / 2}, {sx / 2, sy / 2, sz / 2}},
             std::min({sx, sy, sz}) * 0.22f, c, uvScale);
    rlPopMatrix();
}
static void tiltedZ(float x, float y, float z, float az, float sx, float sy, float sz, Color c,
                    float uvScale = 6.f, float uvOffX = 0.f, float uvOffY = 0.f) {
    rlPushMatrix();
    rlTranslatef(x, y, z);
    rlRotatef(az, 0.f, 0.f, 1.f);
    bevelBox(AABB{{-sx / 2, -sy / 2, -sz / 2}, {sx / 2, sy / 2, sz / 2}},
             std::min({sx, sy, sz}) * 0.18f, c, uvScale, uvOffX, uvOffY);
    rlPopMatrix();
}

template <class SetMat>
static void drawAK(const ViewAnim& a, SetMat setMat) {
    // 1. Воронёная оружейная сталь
    setMat(20);
    box(0, 0.002f, -0.25f, 0.062f, 0.088f, 0.42f, C(54, 56, 62), 7.f);      // ресивер
    box(0, 0.048f, -0.24f, 0.054f, 0.024f, 0.36f, C(64, 67, 74), 8.f);      // крышка ствольной коробки
    box(0, 0.022f, -0.98f, 0.026f, 0.026f, 0.46f, C(40, 42, 48), 9.f);      // ствол
    box(0, 0.048f, -0.82f, 0.020f, 0.020f, 0.20f, C(46, 48, 54), 9.f);      // газовая трубка
    box(0, 0.064f, -1.14f, 0.014f, 0.046f, 0.018f, C(46, 48, 54), 9.f);     // мушка
    box(0, 0.056f, -0.45f, 0.028f, 0.022f, 0.055f, C(58, 60, 66), 9.f);     // прицельная планка
    box(0, 0.022f, -1.21f, 0.030f, 0.030f, 0.048f, C(34, 36, 40), 10.f);    // компенсатор
    // Подвижный магазин (стальной ребристый)
    float magY = 0.f, magZ = 0.f, magRot = 0.f;
    bool showMag = true;
    if (a.reloading) {
        if (a.reload >= 0.15f && a.reload < 0.43f) {
            float u = seg01(a.reload, 0.15f, 0.43f);
            magY = -0.35f * u; magZ = -0.09f * u; magRot = -28.f * u;
        } else if (a.reload >= 0.43f && a.reload < 0.48f) {
            showMag = false;
        } else if (a.reload >= 0.48f && a.reload < 0.68f) {
            float u = 1.f - seg01(a.reload, 0.48f, 0.68f);
            magY = -0.35f * u; magZ = -0.07f * u; magRot = -22.f * u;
        }
    }
    if (showMag) {
        tilted(0, -0.15f + magY, -0.31f + magZ, -18.f + magRot, 0.042f, 0.22f, 0.072f, C(44, 46, 52), 8.f);
        tilted(0, -0.25f + magY, -0.34f + magZ, -26.f + magRot, 0.040f, 0.09f, 0.068f, C(38, 40, 46), 8.f);
    }

    // 2. Полированная затворная рама и рукоятка взвода
    setMat(25);
    float boltPull = 0.f;
    if (a.equip < 1.f) boltPull = std::max(boltPull, bell01(a.equip, 0.42f, 0.88f) * 0.11f);
    if (a.reloading) boltPull = std::max(boltPull, bell01(a.reload, 0.68f, 0.88f) * 0.12f);
    if (a.sinceShot < 0.07f) boltPull = std::max(boltPull, (1.f - a.sinceShot / 0.07f) * 0.075f);
    box(0.028f, 0.018f, -0.29f + boltPull, 0.016f, 0.020f, 0.11f, C(168, 174, 184), 8.f);
    box(0.044f, 0.018f, -0.25f + boltPull, 0.036f, 0.014f, 0.022f, C(186, 192, 202), 8.f);

    // 3. Лакированное дерево с продольными волокнами
    setMat(21);
    box(0, -0.004f, -0.62f, 0.072f, 0.068f, 0.26f, C(158, 92, 42), 5.f);    // нижнее цевьё
    box(0,  0.044f, -0.61f, 0.056f, 0.034f, 0.23f, C(132, 74, 34), 5.f);    // накладка газовой трубки
    box(0, -0.022f,  0.11f, 0.052f, 0.112f, 0.30f, C(152, 86, 38), 4.5f);   // приклад
    tilted(0, -0.115f, -0.02f, 16.f, 0.042f, 0.125f, 0.052f, C(118, 64, 28), 6.f); // пистолетная рукоять
}

template <class SetMat>
static void drawM4(const ViewAnim& a, SetMat setMat) {
    // 1. Оружейная матовая сталь (ресивер, ствол, рельсы Пикатинни)
    setMat(20);
    box(0, 0.002f, -0.25f, 0.062f, 0.090f, 0.40f, C(52, 55, 64), 7.f);      // ресивер
    box(0, 0.074f, -0.24f, 0.034f, 0.038f, 0.27f, C(66, 70, 80), 8.f);      // рукоять/планка
    box(0, 0.012f, -1.01f, 0.024f, 0.024f, 0.38f, C(40, 43, 50), 9.f);      // ствол
    box(0, 0.050f, -1.14f, 0.014f, 0.052f, 0.018f, C(52, 55, 64), 9.f);     // А-мушка
    box(0, 0.012f, -1.21f, 0.030f, 0.030f, 0.050f, C(36, 38, 44), 10.f);    // пламегаситель
    // Планки Пикатинни на цевье
    for (int i = 0; i < 6; ++i)
        box(0, 0.044f, -0.52f - i * 0.048f, 0.036f, 0.012f, 0.022f, C(76, 80, 90), 10.f);

    // 2. Т-рукоятка взвода и окно выброса гильз
    setMat(25);
    float chPull = (a.equip < 1.f) ? bell01(a.equip, 0.40f, 0.84f) * 0.09f : 0.f;
    box(0, 0.044f, -0.04f + chPull, 0.056f, 0.015f, 0.022f, C(155, 162, 174), 9.f);
    float boltFlash = (a.sinceShot < 0.06f) ? 0.045f : 0.f;
    box(0.032f, 0.015f, -0.28f + boltFlash, 0.008f, 0.022f, 0.085f, C(140, 146, 158), 9.f);

    // 3. Рифлёный тактический полимер (цевьё, приклад, рукоять, магазин)
    setMat(22);
    box(0, 0.000f, -0.66f, 0.068f, 0.068f, 0.33f, C(68, 72, 82), 8.f);      // цевьё
    box(0, -0.010f, 0.09f, 0.048f, 0.082f, 0.25f, C(60, 64, 72), 7.f);      // приклад
    tilted(0, -0.112f, -0.01f, 16.f, 0.042f, 0.125f, 0.052f, C(46, 48, 56), 8.f);

    float magY = 0.f;
    bool showMag = true;
    if (a.reloading) {
        if (a.reload >= 0.15f && a.reload < 0.42f) magY = -0.36f * seg01(a.reload, 0.15f, 0.42f);
        else if (a.reload >= 0.42f && a.reload < 0.46f) showMag = false;
        else if (a.reload >= 0.46f && a.reload < 0.68f) magY = -0.36f * (1.f - seg01(a.reload, 0.46f, 0.68f));
    }
    if (showMag) tilted(0, -0.15f + magY, -0.30f, -8.f, 0.042f, 0.19f, 0.062f, C(50, 54, 62), 8.f);
}

template <class SetMat>
static void drawMosin(const ViewAnim& a, SetMat setMat) {
    // 1. Деревянная ложа с тёплым лаком
    setMat(21);
    box(0, -0.026f, -0.06f, 0.052f, 0.088f, 0.78f, C(164, 102, 48), 4.5f);
    box(0, -0.010f, -0.88f, 0.046f, 0.052f, 0.46f, C(148, 90, 42), 5.f);

    // 2. Стальной ствол, кольца и оптика ПУ
    setMat(20);
    box(0, 0.022f, -0.35f, 0.034f, 0.034f, 0.28f, C(96, 102, 112), 8.f);
    box(0, 0.022f, -1.00f, 0.024f, 0.024f, 0.96f, C(84, 90, 100), 9.f);
    box(0, 0.068f, -0.54f, 0.044f, 0.040f, 0.24f, C(42, 45, 52), 8.f);      // оптика
    box(0, 0.044f, -0.49f, 0.016f, 0.032f, 0.032f, C(58, 62, 70), 9.f);     // кронштейн

    // 3. Полированный хромированный затвор (поворачивается и ходит при перезарядке и после выстрела)
    setMat(25);
    float boltRot = 0.f, boltSlide = 0.f;
    if (a.reloading) {
        if (a.reload < 0.14f) boltRot = 65.f * seg01(a.reload, 0.02f, 0.14f);
        else if (a.reload < 0.24f) { boltRot = 65.f; boltSlide = 0.13f * seg01(a.reload, 0.14f, 0.24f); }
        else if (a.reload < 0.72f) { boltRot = 65.f; boltSlide = 0.13f; }
        else if (a.reload < 0.82f) { boltRot = 65.f; boltSlide = 0.13f * (1.f - seg01(a.reload, 0.72f, 0.82f)); }
        else if (a.reload < 0.92f) { boltRot = 65.f * (1.f - seg01(a.reload, 0.82f, 0.92f)); }
    } else if (a.sinceShot > 0.22f && a.sinceShot < 1.05f) {
        float u = (a.sinceShot - 0.22f) / 0.83f;
        boltRot = 65.f * bell01(u, 0.0f, 1.0f);
        boltSlide = 0.12f * bell01(u, 0.18f, 0.82f);
    }
    rlPushMatrix();
    rlTranslatef(0.f, 0.020f, -0.20f + boltSlide);
    rlRotatef(boltRot, 0.f, 0.f, 1.f);
    box(0.040f, 0.f, 0.f, 0.075f, 0.015f, 0.015f, C(196, 202, 212), 10.f);
    box(0.078f, 0.f, 0.f, 0.024f, 0.024f, 0.024f, C(175, 182, 194), 10.f);
    rlPopMatrix();

    // Подача латунных патронов
    if (a.reloading && a.reload >= 0.26f && a.reload <= 0.70f) {
        float sub = std::fmod((a.reload - 0.26f) / 0.146f, 1.f);
        float drop = 0.09f * (1.f - smooth01(sub));
        box(0.f, 0.056f + drop, -0.26f, 0.013f, 0.013f, 0.068f, C(232, 192, 82), 10.f);
    }
}

template <class SetMat>
static void drawPistol(const ViewAnim& a, SetMat setMat) {
    // 1. Полимерная рамка и рукоятка с насечкой
    setMat(22);
    box(0, -0.014f, -0.20f, 0.056f, 0.048f, 0.29f, C(52, 55, 64), 9.f);
    tilted(0, -0.092f, -0.12f, 13.f, 0.050f, 0.135f, 0.070f, C(40, 42, 48), 9.f);

    // Магазин
    float magDrop = 0.f;
    bool showMag = true;
    if (a.reloading) {
        if (a.reload >= 0.12f && a.reload < 0.38f) magDrop = 0.26f * seg01(a.reload, 0.12f, 0.38f);
        else if (a.reload >= 0.38f && a.reload < 0.44f) showMag = false;
        else if (a.reload >= 0.44f && a.reload < 0.68f) magDrop = 0.26f * (1.f - seg01(a.reload, 0.44f, 0.68f));
    }
    if (showMag && magDrop > 0.005f) {
        setMat(20);
        tilted(0, -0.12f - magDrop, -0.11f + magDrop * 0.22f, 13.f, 0.034f, 0.14f, 0.046f, C(68, 72, 80), 9.f);
    }

    // 2. Шлифованный металлический затвор (откат при выстреле)
    setMat(20);
    float slideBack = 0.f;
    if (a.sinceShot < 0.09f) slideBack = (1.f - a.sinceShot / 0.09f) * 0.068f;
    if (a.equip < 1.f) slideBack = std::max(slideBack, bell01(a.equip, 0.42f, 0.85f) * 0.065f);
    if (a.reloading) slideBack = std::max(slideBack, bell01(a.reload, 0.70f, 0.88f) * 0.072f);
    box(0, 0.025f, -0.20f + slideBack, 0.054f, 0.038f, 0.295f, C(112, 118, 130), 8.f);

    // 3. Светящиеся/хромированные прицельные точки и ствол
    setMat(25);
    box(0, 0.046f, -0.33f + slideBack, 0.010f, 0.012f, 0.012f, C(210, 224, 238), 10.f);
    box(-0.014f, 0.046f, -0.07f + slideBack, 0.008f, 0.012f, 0.010f, C(210, 224, 238), 10.f);
    box( 0.014f, 0.046f, -0.07f + slideBack, 0.008f, 0.012f, 0.010f, C(210, 224, 238), 10.f);
    box(0, 0.026f, -0.34f, 0.020f, 0.020f, 0.04f, C(168, 174, 184), 10.f);
}

// ---------- CS2 Керамбит (полностью в кадре, обратный хват, вращение строго вокруг оси кольца Z) ----------
// Локальная система координат ножа:
//   (0, 0, 0) — центр кольца на указательном пальце;
//   плоскость XY — профиль ножа (рукоять идёт вниз-влево, клинок загнут дугой-когтем к центру экрана);
//   ось Z — толщина ножа и ось вращения кольца при прокруте на пальце!
template <class SetMat>
static void drawKarambit(const ViewAnim& a, SetMat setMat) {
    // 1. Полое кольцо для пальца (20 сегментов вокруг (0,0,0)) + полированный внутренний обод
    setMat(20);
    const int ringSegs = 20;
    const float ringR = 0.0225f;
    for (int i = 0; i < ringSegs; ++i) {
        float ang = ((float)i + 0.5f) / (float)ringSegs * 2.f * 3.14159265f;
        float rx = ringR * std::cos(ang), ry = ringR * std::sin(ang);
        tiltedZ(rx, ry, 0.f, ang * 57.29578f, 0.0074f, 0.0095f, 0.0115f, C(62, 66, 78), 10.f);
    }
    setMat(25);
    for (int i = 0; i < ringSegs; ++i) {
        float ang = ((float)i + 0.5f) / (float)ringSegs * 2.f * 3.14159265f;
        float rx = 0.0185f * std::cos(ang), ry = 0.0185f * std::sin(ang);
        tiltedZ(rx, ry, 0.f, ang * 57.29578f, 0.0024f, 0.0078f, 0.0124f, C(190, 200, 218), 12.f);
    }
    // Небольшой тактический выступ (pommel spike) на кольце
    setMat(20);
    tiltedZ(0.022f, 0.018f, 0.f, 38.f, 0.012f, 0.008f, 0.009f, C(54, 58, 70), 10.f);

    // Параметры единой плавной дуги рукояти и клинка (центр дуги C = (-0.115, -0.045))
    const float arcX = -0.115f, arcY = -0.045f, baseR = 0.124f;

    // 2. Эргономичная изогнутая рукоять (theta от +10° до -40°): стальной лайнер + карбон + титановые винты
    const int hSegs = 10;
    const float hA0 = 0.175f, hA1 = -0.698f;
    // Стальной хвостовик (full tang)
    setMat(20);
    for (int i = 0; i < hSegs; ++i) {
        float t = ((float)i + 0.5f) / (float)hSegs;
        float th0 = hA0 + (hA1 - hA0) * ((float)i / (float)hSegs);
        float th1 = hA0 + (hA1 - hA0) * ((float)(i + 1) / (float)hSegs);
        float thm = (th0 + th1) * 0.5f;
        float segLen = baseR * std::fabs(th1 - th0) * 1.24f;
        float groove = 0.0036f * std::sin(t * 3.f * 3.14159265f);
        float hx = arcX + baseR * std::cos(thm);
        float hy = arcY + baseR * std::sin(thm);
        tiltedZ(hx, hy, 0.f, thm * 57.29578f, 0.028f + groove, segLen, 0.010f, C(58, 62, 74), 8.f, t * 0.8f, 0.f);
    }
    // Гарда / упор под палец на стыке рукояти и клинка
    {
        float gx = arcX + (baseR - 0.006f) * std::cos(hA1);
        float gy = arcY + (baseR - 0.006f) * std::sin(hA1);
        tiltedZ(gx, gy, 0.f, hA1 * 57.29578f, 0.036f, 0.015f, 0.0135f, C(50, 54, 66), 9.f);
    }
    // Карбоновые накладки 2x2 Twill с обеих сторон рукояти
    setMat(23);
    for (int i = 0; i < hSegs; ++i) {
        float t = ((float)i + 0.5f) / (float)hSegs;
        float th0 = hA0 + (hA1 - hA0) * ((float)i / (float)hSegs);
        float th1 = hA0 + (hA1 - hA0) * ((float)(i + 1) / (float)hSegs);
        float thm = (th0 + th1) * 0.5f;
        float segLen = baseR * std::fabs(th1 - th0) * 1.18f;
        float groove = 0.0036f * std::sin(t * 3.f * 3.14159265f);
        float hx = arcX + baseR * std::cos(thm);
        float hy = arcY + baseR * std::sin(thm);
        tiltedZ(hx, hy,  0.0046f, thm * 57.29578f, 0.0235f + groove, segLen, 0.0056f, C(46, 50, 58), 6.5f, t * 0.9f, 0.f);
        tiltedZ(hx, hy, -0.0046f, thm * 57.29578f, 0.0235f + groove, segLen, 0.0056f, C(46, 50, 58), 6.5f, t * 0.9f, 0.f);
    }
    // Полированные титановые пины Torx на рукояти
    setMat(25);
    for (float tp : {0.22f, 0.78f}) {
        float th = hA0 + (hA1 - hA0) * tp;
        float px = arcX + baseR * std::cos(th), py = arcY + baseR * std::sin(th);
        tiltedZ(px, py, 0.f, th * 57.29578f, 0.0075f, 0.0075f, 0.0175f, C(195, 206, 224), 10.f);
    }

    // 3. Изогнутый клинок-коготь (18 сегментов, theta от -41° до -140°, плавно сужающийся радиус и ширина)
    const int bSegs = 18;
    const float bA0 = -0.715f, bA1 = -2.443f;

    // 3a. Тело клинка (Doppler Sapphire / Black Pearl + дамасский перелив)
    setMat(24);
    for (int i = 0; i < bSegs; ++i) {
        float t = ((float)i + 0.5f) / (float)bSegs;
        float th0 = bA0 + (bA1 - bA0) * ((float)i / (float)bSegs);
        float th1 = bA0 + (bA1 - bA0) * ((float)(i + 1) / (float)bSegs);
        float thm = (th0 + th1) * 0.5f;
        float rad = baseR - 0.018f * t;
        float segLen = rad * std::fabs(th1 - th0) * 1.24f;
        float wid = 0.036f * std::pow(1.f - t * 0.92f, 0.78f);
        float thick = 0.0062f * (1.f - 0.68f * t);
        float bx = arcX + rad * std::cos(thm);
        float by = arcY + rad * std::sin(thm);
        tiltedZ(bx, by, 0.f, thm * 57.29578f, wid * 0.66f, segLen, thick, C(70, 90, 210), 4.5f, t * 2.2f, 0.3f);
    }

    // 3b. Тёмно-стальной обух (внешняя выпуклая дуга клинка)
    setMat(20);
    for (int i = 0; i < bSegs; ++i) {
        float t = ((float)i + 0.5f) / (float)bSegs;
        float th0 = bA0 + (bA1 - bA0) * ((float)i / (float)bSegs);
        float th1 = bA0 + (bA1 - bA0) * ((float)(i + 1) / (float)bSegs);
        float thm = (th0 + th1) * 0.5f;
        float rad = baseR - 0.018f * t;
        float segLen = rad * std::fabs(th1 - th0) * 1.24f;
        float wid = 0.036f * std::pow(1.f - t * 0.92f, 0.78f);
        float thick = 0.0066f * (1.f - 0.68f * t);
        float spOff = wid * 0.36f;
        float bx = arcX + (rad + spOff) * std::cos(thm);
        float by = arcY + (rad + spOff) * std::sin(thm);
        tiltedZ(bx, by, 0.f, thm * 57.29578f, wid * 0.25f, segLen, thick, C(40, 44, 56), 7.f, t * 1.5f, 0.f);
    }

    // 3c. Зеркально заточенная хромированная кромка (внутренняя вогнутая дуга)
    setMat(25);
    for (int i = 0; i < bSegs; ++i) {
        float t = ((float)i + 0.5f) / (float)bSegs;
        float th0 = bA0 + (bA1 - bA0) * ((float)i / (float)bSegs);
        float th1 = bA0 + (bA1 - bA0) * ((float)(i + 1) / (float)bSegs);
        float thm = (th0 + th1) * 0.5f;
        float rad = baseR - 0.018f * t;
        float segLen = rad * std::fabs(th1 - th0) * 1.24f;
        float wid = 0.036f * std::pow(1.f - t * 0.92f, 0.78f);
        float thick = 0.0032f * (1.f - 0.65f * t);
        float edOff = -wid * 0.37f;
        float bx = arcX + (rad + edOff) * std::cos(thm);
        float by = arcY + (rad + edOff) * std::sin(thm);
        tiltedZ(bx, by, 0.f, thm * 57.29578f, wid * 0.24f, segLen, thick, C(216, 228, 244), 9.f, t * 2.f, 0.f);
    }
    (void)a;
}

void Renderer::drawViewmodel(const Player& p, float wallDist, float scopeAmt) const {
    if (scopeAmt > 0.5f || p.weapons.empty() || !p.alive()) return;
    const Weapon& w = p.weapon();
    const WeaponDef& d = w.def();
    glm::vec3 eye = p.eyePos();
    auto setMat = [this](int id) { setMaterial(id); };

    ViewAnim a;
    a.equip = w.equipProgress();
    a.reload = w.reloadProgress();
    a.reloading = w.reloading();
    a.inspect = w.inspectProgress();
    a.inspecting = w.inspecting();
    a.trickSpin = w.trickSpinProgress();
    a.trickSpinning = w.trickSpinning();
    a.sinceShot = w.sinceShot();

    float moveFrac = p.onGround ? std::clamp(p.speed2d() / 6.f, 0.f, 1.f) : 0.f;
    float nowT = (float)GetTime();
    float bobT = nowT * 9.2f;
    float bobX = std::cos(bobT) * 0.0075f * moveFrac;
    float bobY = std::fabs(std::sin(bobT)) * -0.0095f * moveFrac;

    const Impl::Slot* slot = (p.current >= 0 && p.current < (int)impl_->slots.size()) ? &impl_->slots[p.current] : nullptr;

    rlDisableBackfaceCulling();
    rlPushMatrix();
    rlTranslatef(eye.x, eye.y, eye.z);
    rlRotatef(-p.viewYaw() * 57.29578f, 0.f, 1.f, 0.f);
    rlRotatef(p.viewPitch() * 57.29578f, 1.f, 0.f, 0.f);

    if (slot && slot->has) {
        float kick = d.melee ? 0.f : std::exp(-a.sinceShot * 20.f) * (d.zoomFov > 0.f ? 0.14f : 0.065f);
        float pull = std::clamp((0.9f - wallDist) / 0.9f, 0.f, 1.f);
        rlTranslatef(d.offset.x + bobX, d.offset.y + bobY - pull * 0.12f, d.offset.z + kick + pull * 0.3f);
        rlRotatef(-pull * 25.f, 1.f, 0.f, 0.f);
        rlRotatef(d.rotation.y, 0.f, 1.f, 0.f);
        rlRotatef(d.rotation.x, 1.f, 0.f, 0.f);
        rlRotatef(d.rotation.z, 0.f, 0.f, 1.f);
        setMat(15);
        DrawModel(slot->model, {0.f, 0.f, 0.f}, d.scale, WHITE);
        rlPopMatrix();
        rlEnableBackfaceCulling();
        return;
    }

    // ===== Специальный пайплайн для CS2-керамбита (100% в кадре + прокрут вокруг оси кольца) =====
    if (d.visual == "karambit") {
        // Кольцо-пивот лежит в точке (0, 0, 0) модели — размещаем его так, чтобы весь нож (кольцо + рукоять + клинок)
        // оставался полностью внутри кадра даже на FOV 60 и 4:3!
        float kx = 0.172f + bobX * 1.15f + std::sin(nowT * 1.7f) * 0.0025f;
        float ky = -0.008f + bobY * 1.15f + std::cos(nowT * 2.1f) * 0.0030f;
        float kz = -0.495f;
        float poseYaw = -22.f, posePitch = 10.f, poseRoll = 6.f;
        float ringSpin = 0.f;

        // 1. Анимация доставания (как в CS2: подъём из-под экрана + быстрый 360°+ прокрут на пальце + доводка)
        if (a.equip < 1.f) {
            float u = 1.f - std::pow(1.f - a.equip, 3.f);
            float snap = bell01(a.equip, 0.65f, 1.f) * 14.f;
            kx += 0.13f * (1.f - u);
            ky -= 0.19f * (1.f - u);
            kz += 0.06f * (1.f - u);
            poseYaw += -26.f * (1.f - u);
            posePitch += -18.f * (1.f - u);
            ringSpin += -410.f * (1.f - u) + snap;
        }

        // 2. Трюковой спин на R (спам F+R как в CS2: чёткий прокрут 360° вокруг кольца с подбросом кисти)
        if (a.trickSpinning) {
            float u = smooth01(a.trickSpin);
            float arch = std::sin(u * 3.14159265f);
            ringSpin += -360.f * u;
            ky += 0.024f * arch;
            kx -= 0.014f * arch;
            poseYaw += 10.f * arch;
            posePitch += 8.f * arch;
        }

        // 3. Осмотр на F (как в CS2: вывод ближе к центру -> спин 360° -> плавный показ обеих граней -> флип -> возврат)
        if (a.inspecting) {
            float t = a.inspect;
            float lift = smooth01(std::min(t / 0.16f, 1.f)) * smooth01(std::min((1.f - t) / 0.18f, 1.f));
            kx -= 0.068f * lift;
            ky += 0.044f * lift;
            kz -= 0.028f * lift;
            if (t < 0.24f) {
                ringSpin += -360.f * smooth01(t / 0.24f);
            } else if (t < 0.50f) {
                float u = (t - 0.24f) / 0.26f;
                poseYaw += 46.f * std::sin(u * 3.14159265f);
                posePitch += 16.f * std::sin(u * 3.14159265f);
            } else if (t < 0.66f) {
                ringSpin += -360.f * smooth01((t - 0.50f) / 0.16f);
            } else if (t < 0.84f) {
                float u = (t - 0.66f) / 0.18f;
                poseYaw -= 34.f * std::sin(u * 3.14159265f);
                posePitch -= 10.f * std::sin(u * 3.14159265f);
            } else {
                ringSpin += 360.f * smooth01((t - 0.84f) / 0.16f);
            }
        }

        // 4. Взмах при ударе (ЛКМ): резкий замах -> диагональный порез через центр -> возврат
        if (a.sinceShot < 0.36f) {
            float t = a.sinceShot / 0.36f;
            float wind = bell01(t, 0.f, 0.26f);
            float slash = bell01(t, 0.14f, 0.78f);
            kx += 0.045f * wind - 0.24f * slash;
            ky += 0.035f * wind - 0.055f * slash;
            kz -= 0.15f * slash;
            poseYaw += -22.f * wind + 82.f * slash;
            posePitch += 14.f * wind - 26.f * slash;
            poseRoll += 24.f * wind - 56.f * slash;
        }

        rlTranslatef(kx, ky, kz);
        rlRotatef(poseYaw, 0.f, 1.f, 0.f);
        rlRotatef(posePitch, 1.f, 0.f, 0.f);
        rlRotatef(poseRoll, 0.f, 0.f, 1.f);
        rlRotatef(ringSpin, 0.f, 0.f, 1.f);              // вращение строго вокруг отверстия кольца!
        rlScalef(0.94f, 0.94f, 0.94f);
        drawKarambit(a, setMat);

        rlPopMatrix();
        rlEnableBackfaceCulling();
        return;
    }

    // ===== Огнестрельное оружие (AK-47, M4, Mosin, Pistol) =====
    float kick = std::exp(-a.sinceShot * 20.f) * (d.zoomFov > 0.f ? 0.14f : 0.065f);
    float kickPitch = std::exp(-a.sinceShot * 16.f) * (d.zoomFov > 0.f ? 9.f : 3.5f);
    float pull = std::clamp((0.9f - wallDist) / 0.9f, 0.f, 1.f);

    float eqDrop = 0.f, eqPitch = 0.f, eqRoll = 0.f;
    if (a.equip < 1.f) {
        float u = 1.f - smooth01(a.equip);
        eqDrop = 0.24f * u;
        eqPitch = -32.f * u;
        eqRoll = -22.f * u;
    }
    float relX = 0.f, relY = 0.f, relPitch = 0.f, relRoll = 0.f;
    if (a.reloading) {
        float env = smooth01(std::min(a.reload / 0.14f, 1.f)) * smooth01(std::min((1.f - a.reload) / 0.14f, 1.f));
        float bump = bell01(a.reload, 0.64f, 0.72f);
        relX = -0.04f * env;
        relY = -0.06f * env + 0.022f * bump;
        relPitch = 14.f * env + 5.f * bump;
        relRoll = (d.visual == "mosin" ? -18.f : 28.f) * env;
    }
    float insYaw = 0.f, insRoll = 0.f, insX = 0.f, insY = 0.f;
    if (a.inspecting) {
        float env = smooth01(std::min(a.inspect / 0.18f, 1.f)) * smooth01(std::min((1.f - a.inspect) / 0.20f, 1.f));
        insX = -0.085f * env;
        insY = 0.032f * env;
        insYaw = 38.f * env * std::sin(a.inspect * 3.14159265f * 1.4f);
        insRoll = 36.f * env * std::sin(a.inspect * 3.14159265f * 2.f);
    }

    rlTranslatef(d.offset.x + bobX + relX + insX,
                 d.offset.y + bobY - eqDrop + relY + insY - pull * 0.12f,
                 d.offset.z + kick + pull * 0.3f);
    rlRotatef(-pull * 25.f + eqPitch + relPitch + kickPitch, 1.f, 0.f, 0.f);
    rlRotatef(insYaw, 0.f, 1.f, 0.f);
    rlRotatef(eqRoll + relRoll + insRoll, 0.f, 0.f, 1.f);
    rlRotatef(d.rotation.y, 0.f, 1.f, 0.f);
    rlRotatef(d.rotation.x, 1.f, 0.f, 0.f);
    rlRotatef(d.rotation.z, 0.f, 0.f, 1.f);
    rlScalef(d.scale, d.scale, d.scale);

    if (d.visual == "ak47") drawAK(a, setMat);
    else if (d.visual == "m4") drawM4(a, setMat);
    else if (d.visual == "mosin") drawMosin(a, setMat);
    else drawPistol(a, setMat);

    if (a.sinceShot < 0.048f) {
        float mz = d.visual == "mosin" ? -1.52f : (d.visual == "pistol" ? -0.40f : -1.26f);
        setMat(26);
        box(0, 0.02f, mz, 0.11f, 0.04f, 0.09f, C(255, 224, 108));
        box(0, 0.02f, mz, 0.04f, 0.11f, 0.09f, C(255, 244, 175));
    }

    rlPopMatrix();
    rlEnableBackfaceCulling();
}