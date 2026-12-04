#include "gfx/pbr_textures.hpp"
#include "gfx/gl_utils.hpp"
#include "core/math.hpp"
#include "core/log.hpp"
#include <vector>
#include <cmath>
#include <cstdint>

namespace sp {

namespace {

inline uint8_t toByte(float v) {
    return static_cast<uint8_t>(clampf(v, 0.0f, 1.0f) * 255.0f + 0.5f);
}

inline uint32_t hash2i(int x, int y, uint32_t seed) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u + seed * 1442695041u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

inline float hash2f(int x, int y, uint32_t seed) {
    return static_cast<float>(hash2i(x, y, seed) & 0x00FFFFFFu) / 16777215.0f;
}

// Tileable value noise on period [0, period)
float tileNoise(float u, float v, int period, uint32_t seed) {
    float fx = u * period;
    float fy = v * period;
    int x0 = static_cast<int>(std::floor(fx));
    int y0 = static_cast<int>(std::floor(fy));
    float tx = fx - x0;
    float ty = fy - y0;
    tx = tx * tx * (3.0f - 2.0f * tx);
    ty = ty * ty * (3.0f - 2.0f * ty);

    auto wrap = [period](int k) {
        int r = k % period;
        return r < 0 ? r + period : r;
    };
    int ix0 = wrap(x0), ix1 = wrap(x0 + 1);
    int iy0 = wrap(y0), iy1 = wrap(y0 + 1);

    float n00 = hash2f(ix0, iy0, seed);
    float n10 = hash2f(ix1, iy0, seed);
    float n01 = hash2f(ix0, iy1, seed);
    float n11 = hash2f(ix1, iy1, seed);

    return lerpf(lerpf(n00, n10, tx), lerpf(n01, n11, tx), ty);
}

float tileFbm(float u, float v, int basePeriod, int octaves, uint32_t seed) {
    float sum = 0.0f;
    float amp = 0.5f;
    float norm = 0.0f;
    int p = basePeriod;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * tileNoise(u, v, p, seed + static_cast<uint32_t>(i * 97));
        norm += amp;
        amp *= 0.5f;
        p *= 2;
    }
    return sum / norm;
}

void heightToNormalMap(const std::vector<float>& h, int w, int hh, float strength, std::vector<uint8_t>& outRgba) {
    outRgba.resize(static_cast<size_t>(w * hh * 4));
    for (int y = 0; y < hh; ++y) {
        int ym = (y - 1 + hh) % hh;
        int yp = (y + 1) % hh;
        for (int x = 0; x < w; ++x) {
            int xm = (x - 1 + w) % w;
            int xp = (x + 1) % w;
            float dx = (h[y * w + xp] - h[y * w + xm]) * strength;
            float dy = (h[yp * w + x] - h[ym * w + x]) * strength;
            Vec3 n = normalize(Vec3{-dx, -dy, 1.0f});
            size_t idx = static_cast<size_t>((y * w + x) * 4);
            outRgba[idx + 0] = toByte(n.x * 0.5f + 0.5f);
            outRgba[idx + 1] = toByte(n.y * 0.5f + 0.5f);
            outRgba[idx + 2] = toByte(n.z * 0.5f + 0.5f);
            outRgba[idx + 3] = 255;
        }
    }
}

PbrTextureSet generateAsphalt() {
    constexpr int S = 512;
    std::vector<uint8_t> albedo(S * S * 4);
    std::vector<uint8_t> arm(S * S * 4);
    std::vector<uint8_t> normal;
    std::vector<float> height(S * S);

    for (int y = 0; y < S; ++y) {
        float v = static_cast<float>(y) / S;
        for (int x = 0; x < S; ++x) {
            float u = static_cast<float>(x) / S;

            float macro = tileFbm(u, v, 4, 3, 11);
            float grain = tileFbm(u, v, 32, 3, 29);
            float micro = hash2f(x, y, 71);

            // Racing rubber tracks along u ~ 0.30 and u ~ 0.70
            float dLeft = std::fabs(u - 0.30f);
            float dRight = std::fabs(u - 0.70f);
            float wear = std::exp(-dLeft * dLeft * 110.0f) + std::exp(-dRight * dRight * 110.0f);
            wear = saturate(wear) * (0.65f + 0.35f * tileNoise(u, v, 8, 101));

            // Base dark competition tarmac
            float base = 0.145f + macro * 0.045f + grain * 0.04f + (micro - 0.5f) * 0.035f;
            base -= wear * 0.042f;

            float r = base * 0.98f;
            float g = base * 1.00f;
            float b = base * 1.07f; // Subtle cool slate tint

            // Crisp competition lane markings
            float edgeLine = (std::fabs(u - 0.045f) < 0.015f || std::fabs(u - 0.955f) < 0.015f) ? 1.0f : 0.0f;
            float dashV = std::fmod(v * 2.0f, 1.0f);
            float centerDash = (std::fabs(u - 0.5f) < 0.009f && dashV < 0.45f) ? 0.85f : 0.0f;
            float paint = std::max(edgeLine, centerDash);

            // Slight paint wear
            paint *= clampf(0.82f + grain * 0.35f, 0.0f, 1.0f);

            if (edgeLine > 0.0f) {
                r = lerpf(r, 0.92f, paint);
                g = lerpf(g, 0.94f, paint);
                b = lerpf(b, 0.96f, paint);
            } else if (centerDash > 0.0f) {
                // Subtle Trackmania cyan-white guide line
                r = lerpf(r, 0.72f, paint);
                g = lerpf(g, 0.92f, paint);
                b = lerpf(b, 0.98f, paint);
            }

            float rough = clampf(0.68f + (grain - 0.5f) * 0.18f - wear * 0.24f - paint * 0.14f, 0.28f, 0.88f);
            float ao = clampf(0.84f + grain * 0.16f, 0.7f, 1.0f);
            float h = grain * 0.65f + micro * 0.35f + paint * 0.06f;

            size_t i = static_cast<size_t>(y * S + x);
            height[i] = h;
            albedo[i * 4 + 0] = toByte(r);
            albedo[i * 4 + 1] = toByte(g);
            albedo[i * 4 + 2] = toByte(b);
            albedo[i * 4 + 3] = 0; // No emissive on regular asphalt

            arm[i * 4 + 0] = toByte(ao);
            arm[i * 4 + 1] = toByte(rough);
            arm[i * 4 + 2] = 0;
            arm[i * 4 + 3] = 255;
        }
    }

    heightToNormalMap(height, S, S, 2.2f, normal);
    PbrTextureSet set;
    set.albedo = createTexture2D(S, S, albedo.data(), true, true);
    set.normal = createTexture2D(S, S, normal.data(), false, true);
    set.arm    = createTexture2D(S, S, arm.data(), false, true);
    return set;
}

PbrTextureSet generateBoostPad() {
    constexpr int S = 512;
    std::vector<uint8_t> albedo(S * S * 4);
    std::vector<uint8_t> arm(S * S * 4);
    std::vector<uint8_t> normal;
    std::vector<float> height(S * S);

    for (int y = 0; y < S; ++y) {
        float v = static_cast<float>(y) / S;
        for (int x = 0; x < S; ++x) {
            float u = static_cast<float>(x) / S;

            // Hot-Wheels / Trackmania forward-pointing glowing orange chevrons
            float du = std::fabs(u - 0.5f);
            float chevPhase = std::fmod(v * 3.0f + du * 1.45f, 1.0f);
            bool inTrackCenter = du < 0.40f;
            float chevCore = (inTrackCenter && chevPhase > 0.22f && chevPhase < 0.56f) ? 1.0f : 0.0f;
            float chevBorder = (inTrackCenter && chevPhase > 0.16f && chevPhase < 0.62f) ? 1.0f : 0.0f;
            float sideRail = (du > 0.42f && du < 0.47f) ? 1.0f : 0.0f;

            float metalNoise = tileFbm(u, v, 16, 2, 211);
            float r = 0.09f + metalNoise * 0.04f;
            float g = 0.10f + metalNoise * 0.04f;
            float b = 0.13f + metalNoise * 0.04f;
            float emissive = 0.0f;
            float rough = 0.34f;
            float metallic = 0.72f;
            float h = metalNoise * 0.25f;

            if (chevBorder > 0.5f) {
                r = 1.0f; g = 0.32f; b = 0.04f;
                emissive = 0.72f;
                rough = 0.20f;
                metallic = 0.15f;
                h = 0.75f;
            }
            if (chevCore > 0.5f) {
                float grad = saturate(1.0f - du * 1.5f);
                r = 1.0f;
                g = lerpf(0.45f, 0.85f, grad);
                b = lerpf(0.06f, 0.22f, grad);
                emissive = 1.0f;
                rough = 0.12f;
                h = 0.95f;
            }
            if (sideRail > 0.5f) {
                r = 0.10f; g = 0.85f; b = 1.0f;
                emissive = 0.75f;
                rough = 0.18f;
                h = 0.85f;
            }

            size_t i = static_cast<size_t>(y * S + x);
            height[i] = h;
            albedo[i * 4 + 0] = toByte(r);
            albedo[i * 4 + 1] = toByte(g);
            albedo[i * 4 + 2] = toByte(b);
            albedo[i * 4 + 3] = toByte(emissive);

            arm[i * 4 + 0] = 240;
            arm[i * 4 + 1] = toByte(rough);
            arm[i * 4 + 2] = toByte(metallic);
            arm[i * 4 + 3] = 255;
        }
    }

    heightToNormalMap(height, S, S, 3.0f, normal);
    PbrTextureSet set;
    set.albedo = createTexture2D(S, S, albedo.data(), true, true);
    set.normal = createTexture2D(S, S, normal.data(), false, true);
    set.arm    = createTexture2D(S, S, arm.data(), false, true);
    return set;
}

PbrTextureSet generateIceTrack() {
    constexpr int S = 256;
    std::vector<uint8_t> albedo(S * S * 4);
    std::vector<uint8_t> arm(S * S * 4);
    std::vector<uint8_t> normal;
    std::vector<float> height(S * S);

    for (int y = 0; y < S; ++y) {
        float v = static_cast<float>(y) / S;
        for (int x = 0; x < S; ++x) {
            float u = static_cast<float>(x) / S;
            float cloud = tileFbm(u, v, 6, 3, 307);
            float scratch = tileNoise(u * 3.0f, v * 0.5f, 16, 409);

            float r = 0.64f + cloud * 0.22f + scratch * 0.08f;
            float g = 0.84f + cloud * 0.12f + scratch * 0.04f;
            float b = 0.96f + cloud * 0.04f;

            size_t i = static_cast<size_t>(y * S + x);
            height[i] = cloud * 0.4f + scratch * 0.6f;
            albedo[i * 4 + 0] = toByte(r);
            albedo[i * 4 + 1] = toByte(g);
            albedo[i * 4 + 2] = toByte(b);
            albedo[i * 4 + 3] = 0;

            arm[i * 4 + 0] = 250;
            arm[i * 4 + 1] = toByte(0.10f + scratch * 0.10f);
            arm[i * 4 + 2] = 10;
            arm[i * 4 + 3] = 255;
        }
    }

    heightToNormalMap(height, S, S, 1.4f, normal);
    PbrTextureSet set;
    set.albedo = createTexture2D(S, S, albedo.data(), true, true);
    set.normal = createTexture2D(S, S, normal.data(), false, true);
    set.arm    = createTexture2D(S, S, arm.data(), false, true);
    return set;
}

PbrTextureSet generateCurb() {
    constexpr int S = 256;
    std::vector<uint8_t> albedo(S * S * 4);
    std::vector<uint8_t> arm(S * S * 4);
    std::vector<uint8_t> normal;
    std::vector<float> height(S * S);

    for (int y = 0; y < S; ++y) {
        float v = static_cast<float>(y) / S;
        int stripe = static_cast<int>(std::floor(v * 4.0f)) & 1;
        float seamV = std::fabs(std::fmod(v * 4.0f, 1.0f) - 0.5f);
        float groove = smoothstep(0.45f, 0.50f, seamV);
        for (int x = 0; x < S; ++x) {
            float u = static_cast<float>(x) / S;
            float grit = tileFbm(u, v, 16, 2, 503);
            float r = stripe ? 0.90f : 0.92f;
            float g = stripe ? 0.16f : 0.93f;
            float b = stripe ? 0.13f : 0.95f;
            float shade = (1.0f - groove * 0.35f) * (0.90f + grit * 0.14f);

            size_t i = static_cast<size_t>(y * S + x);
            height[i] = (1.0f - groove) * 0.7f + grit * 0.3f;
            albedo[i * 4 + 0] = toByte(r * shade);
            albedo[i * 4 + 1] = toByte(g * shade);
            albedo[i * 4 + 2] = toByte(b * shade);
            albedo[i * 4 + 3] = 0;

            arm[i * 4 + 0] = toByte(1.0f - groove * 0.35f);
            arm[i * 4 + 1] = toByte(0.46f + grit * 0.16f);
            arm[i * 4 + 2] = 0;
            arm[i * 4 + 3] = 255;
        }
    }

    heightToNormalMap(height, S, S, 2.5f, normal);
    PbrTextureSet set;
    set.albedo = createTexture2D(S, S, albedo.data(), true, true);
    set.normal = createTexture2D(S, S, normal.data(), false, true);
    set.arm    = createTexture2D(S, S, arm.data(), false, true);
    return set;
}

PbrTextureSet generateConcrete() {
    constexpr int S = 256;
    std::vector<uint8_t> albedo(S * S * 4);
    std::vector<uint8_t> arm(S * S * 4);
    std::vector<uint8_t> normal;
    std::vector<float> height(S * S);

    for (int y = 0; y < S; ++y) {
        float v = static_cast<float>(y) / S;
        for (int x = 0; x < S; ++x) {
            float u = static_cast<float>(x) / S;
            float n = tileFbm(u, v, 8, 3, 601);
            float seam = (std::fmod(u * 2.0f, 1.0f) < 0.02f || std::fmod(v * 2.0f, 1.0f) < 0.02f) ? 1.0f : 0.0f;
            float base = (0.68f + n * 0.14f) * (1.0f - seam * 0.25f);

            size_t i = static_cast<size_t>(y * S + x);
            height[i] = n * 0.6f - seam * 0.4f;
            albedo[i * 4 + 0] = toByte(base * 0.99f);
            albedo[i * 4 + 1] = toByte(base * 1.00f);
            albedo[i * 4 + 2] = toByte(base * 1.03f);
            albedo[i * 4 + 3] = 0;

            arm[i * 4 + 0] = toByte(0.92f - seam * 0.25f);
            arm[i * 4 + 1] = toByte(0.72f + n * 0.15f);
            arm[i * 4 + 2] = 0;
            arm[i * 4 + 3] = 255;
        }
    }

    heightToNormalMap(height, S, S, 1.8f, normal);
    PbrTextureSet set;
    set.albedo = createTexture2D(S, S, albedo.data(), true, true);
    set.normal = createTexture2D(S, S, normal.data(), false, true);
    set.arm    = createTexture2D(S, S, arm.data(), false, true);
    return set;
}

PbrTextureSet generateCarbon() {
    constexpr int S = 128;
    std::vector<uint8_t> albedo(S * S * 4);
    std::vector<uint8_t> arm(S * S * 4);
    std::vector<uint8_t> normal;
    std::vector<float> height(S * S);

    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            int cx = (x / 4) % 4;
            int cy = (y / 4) % 4;
            bool warp = ((cx + cy) % 4) < 2;
            float fx = static_cast<float>(x % 4) / 4.0f;
            float fy = static_cast<float>(y % 4) / 4.0f;
            float weave = warp ? std::sin(fx * kPi) : std::sin(fy * kPi);
            float shade = warp ? (0.08f + weave * 0.08f) : (0.05f + weave * 0.06f);

            size_t i = static_cast<size_t>(y * S + x);
            height[i] = weave * (warp ? 0.9f : 0.6f);
            albedo[i * 4 + 0] = toByte(shade);
            albedo[i * 4 + 1] = toByte(shade * 1.02f);
            albedo[i * 4 + 2] = toByte(shade * 1.06f);
            albedo[i * 4 + 3] = 0;

            arm[i * 4 + 0] = 240;
            arm[i * 4 + 1] = toByte(warp ? 0.26f : 0.36f);
            arm[i * 4 + 2] = 60;
            arm[i * 4 + 3] = 255;
        }
    }

    heightToNormalMap(height, S, S, 2.0f, normal);
    PbrTextureSet set;
    set.albedo = createTexture2D(S, S, albedo.data(), true, true);
    set.normal = createTexture2D(S, S, normal.data(), false, true);
    set.arm    = createTexture2D(S, S, arm.data(), false, true);
    return set;
}

PbrTextureSet generateStadiumGrass() {
    constexpr int S = 256;
    std::vector<uint8_t> albedo(S * S * 4);
    std::vector<uint8_t> arm(S * S * 4);
    std::vector<uint8_t> normal;
    std::vector<float> height(S * S);

    for (int y = 0; y < S; ++y) {
        float v = static_cast<float>(y) / S;
        for (int x = 0; x < S; ++x) {
            float u = static_cast<float>(x) / S;
            float stripe = (std::fmod(u * 4.0f, 1.0f) < 0.5f) ? 1.0f : 0.87f;
            float n = tileFbm(u, v, 16, 3, 709);

            float r = (0.13f + n * 0.08f) * stripe;
            float g = (0.38f + n * 0.14f) * stripe;
            float b = (0.12f + n * 0.05f) * stripe;

            size_t i = static_cast<size_t>(y * S + x);
            height[i] = n;
            albedo[i * 4 + 0] = toByte(r);
            albedo[i * 4 + 1] = toByte(g);
            albedo[i * 4 + 2] = toByte(b);
            albedo[i * 4 + 3] = 0;

            arm[i * 4 + 0] = 235;
            arm[i * 4 + 1] = toByte(0.84f);
            arm[i * 4 + 2] = 0;
            arm[i * 4 + 3] = 255;
        }
    }

    heightToNormalMap(height, S, S, 1.5f, normal);
    PbrTextureSet set;
    set.albedo = createTexture2D(S, S, albedo.data(), true, true);
    set.normal = createTexture2D(S, S, normal.data(), false, true);
    set.arm    = createTexture2D(S, S, arm.data(), false, true);
    return set;
}

} // namespace

void PbrTextureSet::destroy() {
    if (albedo) { glDeleteTextures(1, &albedo); albedo = 0; }
    if (normal) { glDeleteTextures(1, &normal); normal = 0; }
    if (arm)    { glDeleteTextures(1, &arm); arm = 0; }
}

void TextureLibrary::init() {
    double t0 = nowSeconds();
    asphalt      = generateAsphalt();
    boostPad     = generateBoostPad();
    iceTrack     = generateIceTrack();
    concrete     = generateConcrete();
    curb         = generateCurb();
    carbon       = generateCarbon();
    stadiumGrass = generateStadiumGrass();

    uint8_t whitePx[4] = {255, 255, 255, 0};
    whiteTex = createTexture2D(1, 1, whitePx, true, true);

    uint8_t flatNormPx[4] = {128, 128, 255, 255};
    flatNormalTex = createTexture2D(1, 1, flatNormPx, false, true);

    SP_LOGI("Procedural PBR textures generated in %.1f ms", (nowSeconds() - t0) * 1000.0);
}

void TextureLibrary::destroy() {
    asphalt.destroy();
    boostPad.destroy();
    iceTrack.destroy();
    concrete.destroy();
    curb.destroy();
    carbon.destroy();
    stadiumGrass.destroy();
    if (whiteTex) { glDeleteTextures(1, &whiteTex); whiteTex = 0; }
    if (flatNormalTex) { glDeleteTextures(1, &flatNormalTex); flatNormalTex = 0; }
}

} // namespace sp
