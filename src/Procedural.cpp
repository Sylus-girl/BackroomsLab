// =====================================================================================
//  Procedural.cpp  ——  运行时程序化纹理生成
//  所有墙面/地面/天花板/灯罩/脚印素材均由哈希随机 + 可平铺 value noise / fBm 生成，
//  程序只读取内存中的像素数组，不加载任何外部图片文件。
// =====================================================================================
#include "Procedural.h"

namespace
{
    // ------------------------------------------------------------------
    //  基础哈希 / 噪声（整数格点哈希，可平铺）
    // ------------------------------------------------------------------
    inline uint32_t hashU32(uint32_t x)
    {
        x ^= x >> 16; x *= 0x7feb352dU;
        x ^= x >> 15; x *= 0x846ca68bU;
        x ^= x >> 16;
        return x;
    }

    inline float hash01(int x, int y, uint32_t seed)
    {
        uint32_t h = hashU32((uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u ^ seed);
        return (float)(h & 0x00FFFFFFu) / 16777215.0f;   // [0,1]
    }

    inline float fade(float t) { return t * t * (3.0f - 2.0f * t); }
    inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }

    // 可平铺 value noise：px/py 为整数格点数（纹理左右上下界正好落在格点上）
    float vnoise(float x, float y, int px, int py, uint32_t seed)
    {
        int ix = (int)std::floor(x), iy = (int)std::floor(y);
        float fx = fade(x - (float)ix), fy = fade(y - (float)iy);
        int x0 = ((ix % px) + px) % px, x1 = (((ix + 1) % px) + px) % px;
        int y0 = ((iy % py) + py) % py, y1 = (((iy + 1) % py) + py) % py;
        float v00 = hash01(x0, y0, seed), v10 = hash01(x1, y0, seed);
        float v01 = hash01(x0, y1, seed), v11 = hash01(x1, y1, seed);
        return lerpf(lerpf(v00, v10, fx), lerpf(v01, v11, fx), fy);
    }

    // 分形叠加噪声，返回 [0,1]
    float fbm(float x, float y, int px, int py, int octaves, float gain, uint32_t seed)
    {
        float sum = 0.0f, amp = 1.0f, norm = 0.0f;
        for (int o = 0; o < octaves; ++o)
        {
            int m = 1 << o;
            sum += amp * vnoise(x * m, y * m, px * m, py * m, seed + (uint32_t)o * 977u);
            norm += amp;
            amp *= gain;
        }
        return sum / norm;
    }

    inline unsigned char toByte(float v)
    {
        v = v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
        return (unsigned char)(v * 255.0f + 0.5f);
    }
}

namespace proc
{

// -------------------------------------------------------------------------------------
//  墙纸：发黄的旧壁纸，细竖条纹 + 纸面颗粒 + 竖向脏痕 + 霉斑 + 踢脚线附近的污垢
// -------------------------------------------------------------------------------------
std::vector<unsigned char> wallpaper(int S)
{
    std::vector<unsigned char> px((size_t)S * S * 4);
    const float baseR = 0.81f, baseG = 0.70f, baseB = 0.36f;

    for (int y = 0; y < S; ++y)
    {
        float v = (float)y / (float)(S - 1);          // 0 = 墙面底部, 1 = 靠天花板
        for (int x = 0; x < S; ++x)
        {
            float u = (float)x / (float)(S - 1);

            // 细竖条纹（16 条一个循环，可平铺）
            float stripe = 0.5f + 0.5f * std::cos(u * 6.2831853f * 16.0f);
            stripe = std::pow(stripe, 4.0f);

            float mottle = fbm(u * 6.0f, v * 6.0f, 6, 6, 4, 0.55f, 1337u);   // 大块色差
            float paper  = fbm(u * 128.0f, v * 128.0f, 128, 128, 2, 0.5f, 77u); // 纸面颗粒
            float grime  = fbm(u * 9.0f, v * 3.0f, 9, 3, 3, 0.5f, 4242u);       // 竖向流痕
            float damp   = fbm(u * 4.0f, v * 4.0f, 4, 4, 4, 0.5f, 2024u);       // 霉斑

            float r = baseR, g = baseG, b = baseB;
            float shade = (0.86f + 0.22f * mottle) * (0.95f + 0.10f * paper) * (1.0f + 0.115f * stripe - 0.045f * (1.0f - stripe));
            r *= shade; g *= shade; b *= shade;

            // 竖向脏痕（从上方流下来的水渍）
            float streak = grime > 0.45f ? (grime - 0.45f) / 0.55f : 0.0f;
            streak = streak * streak * 0.50f;
            r *= 1.0f - streak; g *= 1.0f - streak; b *= 1.0f - streak;

            // 霉斑：偏冷偏绿的暗块
            float blot = damp > 0.52f ? (damp - 0.52f) / 0.48f : 0.0f;
            blot = blot * blot * 0.85f;
            r = lerpf(r, 0.24f, blot);
            g = lerpf(g, 0.22f, blot);
            b = lerpf(b, 0.12f, blot);

            // 靠近地面更脏（v 小的地方）
            float dirt = 1.0f - v / 0.28f;
            dirt = dirt < 0.0f ? 0.0f : dirt;
            float k = 1.0f - 0.45f * dirt * dirt;
            r *= k; g *= k; b *= k;

            size_t o = ((size_t)y * S + x) * 4;
            px[o + 0] = toByte(r);
            px[o + 1] = toByte(g);
            px[o + 2] = toByte(b);
            px[o + 3] = 255;
        }
    }
    return px;
}

// -------------------------------------------------------------------------------------
//  地毯：潮湿发霉的土黄色短绒地毯
// -------------------------------------------------------------------------------------
std::vector<unsigned char> carpet(int S)
{
    std::vector<unsigned char> px((size_t)S * S * 4);
    for (int y = 0; y < S; ++y)
    {
        float v = (float)y / (float)(S - 1);
        for (int x = 0; x < S; ++x)
        {
            float u = (float)x / (float)(S - 1);

            float fiber = fbm(u * 220.0f, v * 220.0f, 220, 220, 2, 0.5f, 5u);   // 绒毛
            float med   = fbm(u * 22.0f, v * 22.0f, 22, 22, 3, 0.55f, 9u);      // 中频起伏
            float low   = fbm(u * 5.0f, v * 5.0f, 5, 5, 4, 0.55f, 13u);         // 大块脏污
            float weave = 0.5f + 0.5f * std::sin((u * 96.0f + v * 96.0f) * 3.14159f);

            float shade = (0.66f + 0.46f * med) * (0.88f + 0.18f * fiber) * (0.95f + 0.08f * weave);
            float r = 0.37f * shade, g = 0.31f * shade, b = 0.17f * shade;

            // 深色污渍
            float st = low > 0.55f ? (low - 0.55f) / 0.45f : 0.0f;
            st = st * st * 0.85f;
            r = lerpf(r, 0.11f, st);
            g = lerpf(g, 0.095f, st);
            b = lerpf(b, 0.055f, st);

            size_t o = ((size_t)y * S + x) * 4;
            px[o + 0] = toByte(r);
            px[o + 1] = toByte(g);
            px[o + 2] = toByte(b);
            px[o + 3] = 255;
        }
    }
    return px;
}

// -------------------------------------------------------------------------------------
//  天花板：矿棉吸音板（2x2 块/贴图）+ 泛黄 + 水渍 + 掉渣
// -------------------------------------------------------------------------------------
std::vector<unsigned char> ceilingTile(int S)
{
    std::vector<unsigned char> px((size_t)S * S * 4);
    for (int y = 0; y < S; ++y)
    {
        float v = (float)y / (float)(S - 1);
        for (int x = 0; x < S; ++x)
        {
            float u = (float)x / (float)(S - 1);

            // 2x2 块：块内编号用于每块亮度不同的“旧板子”
            float tu = u * 2.0f, tv = v * 2.0f;
            int ti = (int)std::floor(tu), tj = (int)std::floor(tv);
            float tileTone = 0.90f + 0.14f * hash01(ti, tj, 808u);

            // 板缝
            float du = std::fabs(tu - std::floor(tu + 0.5f)) * 2.0f;   // 0 在块中心, 1 在缝上
            float dv = std::fabs(tv - std::floor(tv + 0.5f)) * 2.0f;
            float seam = std::max(du, dv);
            float seamMask = seam > 0.985f ? (seam - 0.985f) / 0.015f : 0.0f;

            float speck = fbm(u * 160.0f, v * 160.0f, 160, 160, 2, 0.5f, 31u);  // 板面孔洞
            float low   = fbm(u * 3.0f, v * 3.0f, 3, 3, 4, 0.55f, 57u);          // 水渍

            float shade = (0.80f + 0.22f * speck) * tileTone;
            float r = 0.68f * shade, g = 0.66f * shade, b = 0.58f * shade;

            // 水渍（从中心往外泛黄发褐）
            float water = low > 0.56f ? (low - 0.56f) / 0.44f : 0.0f;
            water = water * water * 0.75f;
            r = lerpf(r, 0.42f, water);
            g = lerpf(g, 0.36f, water);
            b = lerpf(b, 0.24f, water);

            // 板缝压暗
            r *= 1.0f - 0.55f * seamMask;
            g *= 1.0f - 0.55f * seamMask;
            b *= 1.0f - 0.55f * seamMask;

            size_t o = ((size_t)y * S + x) * 4;
            px[o + 0] = toByte(r);
            px[o + 1] = toByte(g);
            px[o + 2] = toByte(b);
            px[o + 3] = 255;
        }
    }
    return px;
}

// -------------------------------------------------------------------------------------
//  荧光灯灯罩：亮斑 + 灯管分格 + 边缘金属框
// -------------------------------------------------------------------------------------
std::vector<unsigned char> lampPanel(int S)
{
    std::vector<unsigned char> px((size_t)S * S * 4);
    for (int y = 0; y < S; ++y)
    {
        float v = (float)y / (float)(S - 1);
        for (int x = 0; x < S; ++x)
        {
            float u = (float)x / (float)(S - 1);

            // 边缘金属框（u 方向为长边，v 为短边）
            float edgeU = std::min(u, 1.0f - u);
            float edgeV = std::min(v, 1.0f - v);
            float frame = std::min(edgeU * 6.0f, edgeV * 6.0f);   // <1 表示在框内
            bool inFrame = (edgeU < 0.06f) || (edgeV < 0.16f);

            float base = 1.0f;
            if (inFrame)
            {
                base = 0.30f + 0.25f * frame;   // 金属框偏暗
            }
            else
            {
                // 灯管分格：三根灯管
                float tube = std::sin(v * 3.14159f * 3.0f);
                base = 0.93f + 0.07f * tube;
                // 中心更亮
                float cx = (u - 0.5f) * 2.0f, cy = (v - 0.5f) * 2.0f;
                base *= 1.0f - 0.18f * (cx * cx * 0.3f + cy * cy * 0.5f);
                // 少量灰尘斑点
                float dust = hash01((int)(u * 97.0f), (int)(v * 61.0f), 3u);
                if (dust > 0.90f) base *= 0.55f;
            }

            float r = 1.00f * base, g = 0.985f * base, b = 0.90f * base;
            size_t o = ((size_t)y * S + x) * 4;
            px[o + 0] = toByte(r);
            px[o + 1] = toByte(g);
            px[o + 2] = toByte(b);
            px[o + 3] = 255;
        }
    }
    return px;
}

// -------------------------------------------------------------------------------------
//  脚印贴花：一个鞋底形状的 alpha 遮罩（画在地毯上的一组湿脚印）
// -------------------------------------------------------------------------------------
std::vector<unsigned char> footprint(int S)
{
    std::vector<unsigned char> px((size_t)S * S * 4);
    for (int y = 0; y < S; ++y)
    {
        float v = (float)y / (float)(S - 1);
        for (int x = 0; x < S; ++x)
        {
            float u = (float)x / (float)(S - 1);

            // 鞋底半宽随纵向位置变化：前掌最宽、足弓收窄、后跟略收
            float wv;
            if (v < 0.30f)
            {
                float t = (0.30f - v) / 0.27f;
                wv = 0.300f * std::sqrt(std::max(0.0f, 1.0f - t * t));
            }
            else if (v < 0.58f)
            {
                float t = (v - 0.30f) / 0.28f;
                wv = 0.268f - 0.045f * std::sin(t * 3.14159f);
            }
            else
            {
                float t = (v - 0.78f) / 0.22f;
                wv = 0.245f * std::sqrt(std::max(0.0f, 1.0f - t * t));
            }

            float d = (wv > 1e-4f) ? std::fabs(u - 0.5f) / wv : 10.0f;
            float alpha = 1.0f - fade(std::min(std::max((d - 0.80f) / 0.20f, 0.0f), 1.0f));

            // 足弓处稍淡（鞋底中部不接触地面）
            if (v > 0.32f && v < 0.56f)
                alpha *= 1.0f - 0.28f * std::sin((v - 0.32f) / 0.24f * 3.14159f);

            // 细微的湿痕噪声，避免看起来像纯色贴纸
            float n = hash01((int)(u * 61.0f), (int)(v * 61.0f), 1234u);
            alpha *= 0.88f + 0.12f * n;

            size_t o = ((size_t)y * S + x) * 4;
            px[o + 0] = toByte(0.115f);
            px[o + 1] = toByte(0.100f);
            px[o + 2] = toByte(0.070f);
            px[o + 3] = toByte(alpha * 0.78f);
        }
    }
    return px;
}
// -------------------------------------------------------------------------------------
//  上传纹理
// -------------------------------------------------------------------------------------
GLuint upload(const std::vector<unsigned char>& rgba, int size, bool repeat)
{
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, size, size, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glGenerateMipmap(GL_TEXTURE_2D);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    GLint wrap = repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);

    // 各向异性过滤（GL_EXT_texture_filter_anisotropic，若不支持会被驱动忽略）
    const float aniso = 8.0f;
    glTexParameterf(GL_TEXTURE_2D, 0x84FE /*GL_TEXTURE_MAX_ANISOTROPY_EXT*/, aniso);

    glBindTexture(GL_TEXTURE_2D, 0);
    return tex;
}

} // namespace proc
