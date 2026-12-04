#include "gfx/shaders.hpp"
#include "gfx/gl_utils.hpp"
#include "core/log.hpp"

namespace sp {

namespace {

// ============================================================================
// 1. PBR + Clearcoat + Normal Map + 9-tap PCF Shadow + Analytical Sky IBL
// ============================================================================
constexpr const char* kPbrVS = R"(#version 300 es
precision highp float;

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aTangent;
layout(location = 3) in vec2 aUV;
layout(location = 4) in vec4 aColor;

uniform mat4 uModel;
uniform mat4 uViewProj;
uniform mat4 uLightSpace;
uniform vec4 uTexParams; // xy = scale, zw = scroll

out vec3 vWorldPos;
out vec3 vNormal;
out vec3 vTangent;
out vec3 vBitangent;
out vec2 vUV;
out vec4 vColor;
out vec4 vLightSpacePos;

void main() {
    vec4 worldPos = uModel * vec4(aPos, 1.0);
    vWorldPos = worldPos.xyz;

    mat3 normalMat = transpose(inverse(mat3(uModel)));
    vec3 N = normalize(normalMat * aNormal);
    vec3 T = normalize(mat3(uModel) * aTangent.xyz);
    T = normalize(T - dot(T, N) * N);
    vec3 B = cross(N, T) * aTangent.w;

    vNormal = N;
    vTangent = T;
    vBitangent = B;
    vUV = aUV * uTexParams.xy + uTexParams.zw;
    vColor = aColor;
    // Slight normal offset prevents shadow acne on curved surfaces & banked turns
    vLightSpacePos = uLightSpace * vec4(worldPos.xyz + N * 0.08, 1.0);

    gl_Position = uViewProj * worldPos;
}
)";

constexpr const char* kPbrFS = R"(#version 300 es
precision highp float;

in vec3 vWorldPos;
in vec3 vNormal;
in vec3 vTangent;
in vec3 vBitangent;
in vec2 vUV;
in vec4 vColor;
in vec4 vLightSpacePos;

uniform vec3 uCameraPos;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform vec4 uBaseColor;
uniform vec3 uEmissiveColor;
uniform vec4 uMatParams; // x=roughness, y=metallic, z=clearcoat, w=clearcoatRough
uniform vec4 uFlags;     // x=useTextures, y=texEmissiveBoost, z=shadowTexelSize, w=time

uniform sampler2D uAlbedoMap;
uniform sampler2D uNormalMap;
uniform sampler2D uArmMap;
uniform sampler2D uShadowMap;

layout(location = 0) out vec4 fragColor;

const float PI = 3.14159265359;

float D_GGX(float NdotH, float roughness) {
    float a = roughness * roughness;
    float a2 = a * a;
    float denom = NdotH * NdotH * (a2 - 1.0) + 1.0;
    return a2 / max(PI * denom * denom, 1e-5);
}

float G_SchlickGGX(float NdotV, float roughness) {
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return NdotV / max(NdotV * (1.0 - k) + k, 1e-5);
}

float G_Smith(float NdotV, float NdotL, float roughness) {
    return G_SchlickGGX(NdotV, roughness) * G_SchlickGGX(NdotL, roughness);
}

vec3 F_Schlick(float cosTheta, vec3 F0) {
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

// Analytical sunlit stadium sky reflection for crisp automotive & asphalt IBL
vec3 evalSkyIBL(vec3 R, float roughness) {
    float up = clamp(R.y, -1.0, 1.0);
    vec3 zenith = vec3(0.11, 0.34, 0.78);
    vec3 horizon = vec3(0.68, 0.84, 0.98);
    vec3 ground = vec3(0.16, 0.21, 0.17);

    vec3 sky = mix(horizon, zenith, pow(max(up, 0.0), 0.55));
    // Warm horizon band
    float hBand = exp(-abs(up) * 9.0);
    sky += vec3(0.22, 0.20, 0.16) * hBand;
    vec3 env = up >= 0.0 ? sky : mix(horizon * 0.65, ground, clamp(-up * 2.5, 0.0, 1.0));

    // Specular sun lobe in environment reflection
    float sunDot = max(dot(R, uSunDir), 0.0);
    float sunExp = mix(180.0, 6.0, roughness * roughness);
    env += uSunColor * pow(sunDot, sunExp) * mix(1.4, 0.18, roughness);
    return env;
}

float sampleShadowPCF(vec4 lightSpacePos, float NdotL) {
    vec3 proj = lightSpacePos.xyz / lightSpacePos.w;
    proj = proj * 0.5 + 0.5;
    if (proj.z > 1.0 || proj.x < 0.01 || proj.x > 0.99 || proj.y < 0.01 || proj.y > 0.99) {
        return 1.0;
    }

    float bias = max(0.0012 * (1.0 - NdotL), 0.0005);
    float texel = uFlags.z;
    float shadow = 0.0;
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            float pcfDepth = texture(uShadowMap, proj.xy + vec2(float(x), float(y)) * texel).r;
            shadow += (proj.z - bias <= pcfDepth) ? 1.0 : 0.0;
        }
    }
    shadow /= 9.0;

    // Fade smoothly at shadow frustum edges
    vec2 edgeDist = min(proj.xy, 1.0 - proj.xy);
    float fade = smoothstep(0.01, 0.08, min(edgeDist.x, edgeDist.y));
    return mix(1.0, shadow, fade);
}

void main() {
    vec3 albedo = uBaseColor.rgb * vColor.rgb;
    float ao = vColor.a;
    float roughness = uMatParams.x;
    float metallic = uMatParams.y;
    float clearcoat = uMatParams.z;
    float clearcoatRough = uMatParams.w;
    float texEmissiveMask = 0.0;

    vec3 N = normalize(vNormal);

    if (uFlags.x > 0.5) {
        vec4 texAlb = texture(uAlbedoMap, vUV);
        vec3 texArm = texture(uArmMap, vUV).rgb;
        vec3 mapN = texture(uNormalMap, vUV).xyz * 2.0 - 1.0;

        albedo *= texAlb.rgb;
        texEmissiveMask = texAlb.a;
        ao *= texArm.r;
        roughness = clamp(roughness * texArm.g, 0.04, 0.98);
        metallic = clamp(metallic + texArm.b, 0.0, 1.0);

        mat3 TBN = mat3(normalize(vTangent), normalize(vBitangent), N);
        N = normalize(TBN * mapN);
    }

    vec3 V = normalize(uCameraPos - vWorldPos);
    vec3 L = normalize(uSunDir);
    vec3 H = normalize(V + L);

    float NdotV = max(dot(N, V), 0.001);
    float NdotL = max(dot(N, L), 0.0);
    float NdotH = max(dot(N, H), 0.0);
    float HdotV = max(dot(H, V), 0.0);

    vec3 F0 = mix(vec3(0.04), albedo, metallic);

    // Direct sunlight Cook-Torrance BRDF
    float D = D_GGX(NdotH, roughness);
    float G = G_Smith(NdotV, NdotL, roughness);
    vec3  F = F_Schlick(HdotV, F0);

    vec3 specular = (D * G * F) / max(4.0 * NdotV * NdotL, 0.001);
    vec3 kD = (1.0 - F) * (1.0 - metallic);
    vec3 diffuse = kD * albedo / PI;

    // Automotive Clearcoat specular lobe (for hero car paint & glass)
    if (clearcoat > 0.01) {
        float Dc = D_GGX(NdotH, clearcoatRough);
        float Gc = G_Smith(NdotV, NdotL, clearcoatRough);
        float Fc = 0.04 + 0.96 * pow(1.0 - HdotV, 5.0);
        float ccSpec = (Dc * Gc * Fc) / max(4.0 * NdotV * NdotL, 0.001);
        specular += vec3(ccSpec) * clearcoat;
    }

    float shadow = sampleShadowPCF(vLightSpacePos, NdotL);
    vec3 directLight = (diffuse + specular) * uSunColor * NdotL * shadow;

    // Indirect IBL: hemisphere sky diffuse + analytical environment reflection
    vec3 skyUp = vec3(0.28, 0.52, 0.90);
    vec3 groundBounce = vec3(0.18, 0.19, 0.17);
    vec3 irradiance = mix(groundBounce, skyUp, N.y * 0.5 + 0.5);
    vec3 F_ibl = F_Schlick(NdotV, F0);
    vec3 kD_ibl = (1.0 - F_ibl) * (1.0 - metallic);

    vec3 R = reflect(-V, N);
    vec3 prefiltered = evalSkyIBL(R, roughness);
    float specAtten = pow(1.0 - roughness, 1.8);
    vec3 ambient = (kD_ibl * albedo * irradiance * 0.65 + prefiltered * F_ibl * specAtten) * ao;

    if (clearcoat > 0.01) {
        float FcIbl = 0.04 + 0.96 * pow(1.0 - NdotV, 5.0);
        ambient += evalSkyIBL(R, clearcoatRough) * FcIbl * clearcoat * ao * 1.25;
    }

    // HDR emissive (glowing boost chevrons, car brake lights, checkpoint gates)
    vec3 emissive = uEmissiveColor;
    if (texEmissiveMask > 0.01 && uFlags.y > 0.01) {
        emissive += albedo * texEmissiveMask * uFlags.y;
    }

    vec3 color = directLight + ambient + emissive;

    // Subtle crisp atmospheric aerial perspective haze
    float dist = length(uCameraPos - vWorldPos);
    float fogFactor = clamp(1.0 - exp(-dist * 0.00038), 0.0, 0.55);
    vec3 fogColor = mix(vec3(0.50, 0.72, 0.96), vec3(0.95, 0.91, 0.84), pow(max(dot(-V, L), 0.0), 4.0) * 0.30);
    color = mix(color, fogColor, fogFactor);

    fragColor = vec4(color, uBaseColor.a);
}
)";

// ============================================================================
// 2. Shadow Map Depth Shader
// ============================================================================
constexpr const char* kShadowVS = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 aPos;
uniform mat4 uLightMVP;
void main() {
    gl_Position = uLightMVP * vec4(aPos, 1.0);
}
)";

constexpr const char* kShadowFS = R"(#version 300 es
precision mediump float;
void main() {}
)";

// ============================================================================
// 3. Procedural Atmospheric Stadium Sky Dome (Fullscreen Triangle)
// ============================================================================
constexpr const char* kSkyVS = R"(#version 300 es
precision highp float;
out vec2 vNDC;
void main() {
    vec2 pos[3] = vec2[3](vec2(-1.0, -1.0), vec2(3.0, -1.0), vec2(-1.0, 3.0));
    vNDC = pos[gl_VertexID];
    gl_Position = vec4(vNDC, 0.9999, 1.0);
}
)";

constexpr const char* kSkyFS = R"(#version 300 es
precision highp float;
in vec2 vNDC;
uniform mat4 uInvViewProj;
uniform vec3 uCameraPos;
uniform vec3 uSunDir;
uniform float uTime;

layout(location = 0) out vec4 fragColor;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float noise2(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbmClouds(vec2 p) {
    float v = 0.0;
    float a = 0.5;
    for (int i = 0; i < 4; ++i) {
        v += a * noise2(p);
        p = p * 2.03 + vec2(13.1, 7.7);
        a *= 0.5;
    }
    return v;
}

void main() {
    vec4 worldFar = uInvViewProj * vec4(vNDC, 1.0, 1.0);
    vec3 dir = normalize(worldFar.xyz / worldFar.w - uCameraPos);

    float h = clamp(dir.y, -0.2, 1.0);
    vec3 zenith = vec3(0.08, 0.30, 0.78);
    vec3 midSky = vec3(0.28, 0.60, 0.95);
    vec3 horizon = vec3(0.74, 0.88, 1.00);

    vec3 sky = mix(horizon, midSky, smoothstep(0.0, 0.28, max(h, 0.0)));
    sky = mix(sky, zenith, smoothstep(0.22, 0.85, max(h, 0.0)));

    // Below horizon distant atmosphere
    if (h < 0.0) {
        sky = mix(horizon * 0.85, vec3(0.25, 0.38, 0.32), clamp(-h * 5.0, 0.0, 1.0));
    }

    // Mie sun halo + crisp HDR solar disc
    float sunDot = max(dot(dir, normalize(uSunDir)), 0.0);
    sky += vec3(1.0, 0.86, 0.62) * pow(sunDot, 8.0) * 0.38;
    sky += vec3(1.0, 0.94, 0.80) * pow(sunDot, 96.0) * 1.1;
    sky += vec3(3.2, 3.0, 2.5) * smoothstep(0.9991, 0.9996, sunDot);

    // High-altitude sunlit stadium cirrus clouds
    if (dir.y > 0.03) {
        vec2 cloudUV = dir.xz / (dir.y + 0.16) * 0.65 + vec2(uTime * 0.005, uTime * 0.002);
        float c = fbmClouds(cloudUV);
        float cloudMask = smoothstep(0.52, 0.80, c) * smoothstep(0.03, 0.22, dir.y);
        vec3 cloudCol = mix(vec3(0.88, 0.93, 0.99), vec3(1.25, 1.20, 1.12), pow(sunDot, 3.0) * 0.6);
        sky = mix(sky, cloudCol, cloudMask * 0.55);
    }

    fragColor = vec4(sky, 1.0);
}
)";

// ============================================================================
// 4. Post-Processing: Bloom Extract, Separable Blur, ACES Tonemap Composite
// ============================================================================
constexpr const char* kFullScreenVS = R"(#version 300 es
precision highp float;
out vec2 vUV;
void main() {
    vec2 pos[3] = vec2[3](vec2(-1.0, -1.0), vec2(3.0, -1.0), vec2(-1.0, 3.0));
    vUV = pos[gl_VertexID] * 0.5 + 0.5;
    gl_Position = vec4(pos[gl_VertexID], 0.0, 1.0);
}
)";

constexpr const char* kBloomExtractFS = R"(#version 300 es
precision highp float;
in vec2 vUV;
uniform sampler2D uScene;
uniform float uThreshold;
layout(location = 0) out vec4 fragColor;

void main() {
    vec3 c = texture(uScene, vUV).rgb;
    float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
    float soft = clamp((lum - uThreshold + 0.25) / 0.5, 0.0, 1.0);
    float contrib = max(lum - uThreshold, 0.0) / max(lum, 0.0001);
    vec3 bloom = c * max(contrib, soft * soft * 0.22);
    fragColor = vec4(min(bloom, vec3(6.0)), 1.0);
}
)";

constexpr const char* kBloomBlurFS = R"(#version 300 es
precision highp float;
in vec2 vUV;
uniform sampler2D uTex;
uniform vec2 uTexelOffset;
layout(location = 0) out vec4 fragColor;

void main() {
    const float w[5] = float[5](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);
    vec3 res = texture(uTex, vUV).rgb * w[0];
    for (int i = 1; i < 5; ++i) {
        vec2 off = uTexelOffset * float(i);
        res += texture(uTex, vUV + off).rgb * w[i];
        res += texture(uTex, vUV - off).rgb * w[i];
    }
    fragColor = vec4(res, 1.0);
}
)";

constexpr const char* kCompositeFS = R"(#version 300 es
precision highp float;
in vec2 vUV;
uniform sampler2D uScene;
uniform sampler2D uBloom;
uniform float uExposure;
uniform float uBloomStrength;
uniform float uSpeedFactor; // [0..1] for high-speed subtle radial drama
layout(location = 0) out vec4 fragColor;

vec3 acesToneMap(vec3 x) {
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec2 centered = vUV - 0.5;
    float r2 = dot(centered, centered);

    // Subtle chromatic edge punch only at extreme speed (> 260 km/h)
    vec3 hdr;
    if (uSpeedFactor > 0.05) {
        vec2 ca = centered * (0.0055 * uSpeedFactor * r2);
        hdr.r = texture(uScene, vUV + ca).r;
        hdr.g = texture(uScene, vUV).g;
        hdr.b = texture(uScene, vUV - ca).b;
    } else {
        hdr = texture(uScene, vUV).rgb;
    }

    vec3 bloom = texture(uBloom, vUV).rgb;
    hdr += bloom * uBloomStrength;
    hdr *= uExposure;

    // Gentle racing vignette intensifying with speed
    float vig = 1.0 - r2 * (0.28 + 0.36 * uSpeedFactor);
    hdr *= clamp(vig, 0.45, 1.0);

    vec3 ldr = acesToneMap(hdr);
    // Subtle saturation boost for crisp arcade vividness
    float luma = dot(ldr, vec3(0.2126, 0.7152, 0.0722));
    ldr = mix(vec3(luma), ldr, 1.08);
    ldr = pow(clamp(ldr, 0.0, 1.0), vec3(1.0 / 2.2));
    fragColor = vec4(ldr, 1.0);
}
)";

// ============================================================================
// 5. Crisp 2D UI & Vector HUD Shader
// ============================================================================
constexpr const char* kUiVS = R"(#version 300 es
precision highp float;
layout(location = 0) in vec2 aPos;   // NDC [-1..1]
layout(location = 1) in vec2 aUV;
layout(location = 2) in vec4 aColor;
out vec2 vUV;
out vec4 vColor;
void main() {
    vUV = aUV;
    vColor = aColor;
    gl_Position = vec4(aPos, 0.0, 1.0);
}
)";

constexpr const char* kUiFS = R"(#version 300 es
precision mediump float;
in vec2 vUV;
in vec4 vColor;
layout(location = 0) out vec4 fragColor;
void main() {
    fragColor = vColor;
}
)";

// ============================================================================
// 6. Additive HDR Soft-Glow 3D Particle Shader
// ============================================================================
constexpr const char* kParticleVS = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aUV;
layout(location = 2) in vec4 aColor;
uniform mat4 uViewProj;
out vec2 vUV;
out vec4 vColor;
void main() {
    vUV = aUV;
    vColor = aColor;
    gl_Position = uViewProj * vec4(aPos, 1.0);
}
)";

constexpr const char* kParticleFS = R"(#version 300 es
precision highp float;
in vec2 vUV;
in vec4 vColor;
layout(location = 0) out vec4 fragColor;
void main() {
    vec2 d = vUV * 2.0 - 1.0;
    float r2 = dot(d, d);
    if (r2 > 1.0) discard;
    float radial = exp(-r2 * 3.4) * (1.0 - r2);
    fragColor = vec4(vColor.rgb * radial, vColor.a * radial);
}
)";

} // namespace

bool ShaderLibrary::init() {
    pbrProg = linkProgram(kPbrVS, kPbrFS, "PBR");
    shadowProg = linkProgram(kShadowVS, kShadowFS, "Shadow");
    skyProg = linkProgram(kSkyVS, kSkyFS, "Sky");
    bloomExtractProg = linkProgram(kFullScreenVS, kBloomExtractFS, "BloomExtract");
    bloomBlurProg = linkProgram(kFullScreenVS, kBloomBlurFS, "BloomBlur");
    compositeProg = linkProgram(kFullScreenVS, kCompositeFS, "Composite");
    uiProg = linkProgram(kUiVS, kUiFS, "UI");
    particleProg = linkProgram(kParticleVS, kParticleFS, "Particle");

    if (!pbrProg || !shadowProg || !skyProg || !bloomExtractProg || !bloomBlurProg || !compositeProg || !uiProg || !particleProg) {
        SP_LOGE("One or more shaders failed to compile/link");
        return false;
    }

    pbr.uModel          = glGetUniformLocation(pbrProg, "uModel");
    pbr.uViewProj       = glGetUniformLocation(pbrProg, "uViewProj");
    pbr.uLightSpace     = glGetUniformLocation(pbrProg, "uLightSpace");
    pbr.uCameraPos      = glGetUniformLocation(pbrProg, "uCameraPos");
    pbr.uSunDir         = glGetUniformLocation(pbrProg, "uSunDir");
    pbr.uSunColor       = glGetUniformLocation(pbrProg, "uSunColor");
    pbr.uBaseColor      = glGetUniformLocation(pbrProg, "uBaseColor");
    pbr.uEmissiveColor  = glGetUniformLocation(pbrProg, "uEmissiveColor");
    pbr.uMatParams      = glGetUniformLocation(pbrProg, "uMatParams");
    pbr.uTexParams      = glGetUniformLocation(pbrProg, "uTexParams");
    pbr.uFlags          = glGetUniformLocation(pbrProg, "uFlags");
    pbr.uAlbedoMap      = glGetUniformLocation(pbrProg, "uAlbedoMap");
    pbr.uNormalMap      = glGetUniformLocation(pbrProg, "uNormalMap");
    pbr.uArmMap         = glGetUniformLocation(pbrProg, "uArmMap");
    pbr.uShadowMap      = glGetUniformLocation(pbrProg, "uShadowMap");

    SP_LOGI("All GLES 3.2 shaders compiled and linked successfully");
    return true;
}

void ShaderLibrary::destroy() {
    auto del = [](GLuint& p) { if (p) { glDeleteProgram(p); p = 0; } };
    del(pbrProg);
    del(shadowProg);
    del(skyProg);
    del(bloomExtractProg);
    del(bloomBlurProg);
    del(compositeProg);
    del(uiProg);
    del(particleProg);
}

} // namespace sp
