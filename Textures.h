// Textures.h —— 全部纹理由代码在运行时按算法生成（周期函数 / 值噪声 / 哈希随机 / 网格线条）
// 不读取任何外部图片文件
#pragma once

#include <glad/gl.h>
#include <cmath>
#include <cstdio>
#include <vector>
#include <algorithm>

namespace proc
{
// ---------------- 哈希与值噪声 ----------------
inline unsigned int hashU(unsigned int x, unsigned int y)
{
    unsigned int h = x * 374761393u + y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= (h >> 16);
    return h & 0x00FFFFFFu;
}

inline float hashF(int x, int y)
{
    return (float)hashU((unsigned)(x + 8192), (unsigned)(y + 8192)) / 16777215.0f;
}

// 周期为 period 的可平铺值噪声（格点索引取模，保证纹理四周无缝）
inline float valueNoiseTiled(float u, float v, int period)
{
    float fx = u * (float)period, fy = v * (float)period;
    int ix = (int)std::floor(fx), iy = (int)std::floor(fy);
    float dx = fx - ix, dy = fy - iy;
    float sxd = dx * dx * (3.0f - 2.0f * dx);
    float syd = dy * dy * (3.0f - 2.0f * dy);

    auto P = [period](int i) { int m = i % period; return m < 0 ? m + period : m; };

    float a = hashF(P(ix), P(iy));
    float b = hashF(P(ix + 1), P(iy));
    float c = hashF(P(ix), P(iy + 1));
    float d = hashF(P(ix + 1), P(iy + 1));

    float top = a * (1.0f - sxd) + b * sxd;
    float bottom = c * (1.0f - sxd) + d * sxd;
    return top * (1.0f - syd) + bottom * syd;
}

// 分形叠加（每层频率都是整数，整体保持可平铺）
inline float fbmTiled(float u, float v, int basePeriod, int octaves)
{
    float sum = 0.0f, amp = 0.5f;
    int period = basePeriod;
    for (int i = 0; i < octaves; i++)
    {
        sum += amp * valueNoiseTiled(u, v, period);
        period *= 2;
        amp *= 0.5f;
    }
    return sum;
}

inline float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

// ---------------- 纹理上传 ----------------
inline GLuint uploadRGB(int size, const std::vector<unsigned char>& pixels)
{
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, size, size, 0, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);

    // 重复平铺 + 三线性过滤，墙面/地毯可以无缝延伸
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
    return tex;
}

// ---------------- 墙纸：黄色底 + 细竖纹 + 污渍 + 拼缝 ----------------
inline GLuint makeWallTexture(int S = 512)
{
    std::vector<unsigned char> px(S * S * 3);
    for (int y = 0; y < S; y++)
    for (int x = 0; x < S; x++)
    {
        float u = (float)x / S, v = (float)y / S;   // 一张图代表 2 米

        // 底色：后室经典的陈旧黄
        float r = 0.845f, g = 0.800f, b = 0.560f;

        // 竖向细条纹（周期函数）
        float stripe = 0.012f * std::sin(u * 2.0f * 3.14159265f * 64.0f);
        r += stripe; g += stripe; b += stripe * 0.8f;

        // 0.5 米一条墙纸拼缝
        float seam = std::abs(std::fmod(u * 4.0f, 1.0f) - 0.5f);
        float seamDark = (seam > 0.485f) ? 0.05f : 0.0f;

        // 大尺度污渍与褪色（值噪声）
        float stain = fbmTiled(u, v, 3, 4);
        float dark = 0.90f - 0.10f * stain;

        // 细颗粒
        float grain = (hashF(x, y) - 0.5f) * 0.018f;

        r = r * dark - seamDark + grain;
        g = g * dark - seamDark + grain;
        b = b * dark - seamDark * 0.9f + grain;

        int i = (y * S + x) * 3;
        px[i + 0] = (unsigned char)(clamp01(r) * 255.0f);
        px[i + 1] = (unsigned char)(clamp01(g) * 255.0f);
        px[i + 2] = (unsigned char)(clamp01(b) * 255.0f);
    }
    return uploadRGB(S, px);
}

// ---------------- 地毯：灰褐色 + 纤维颗粒 + 大块脏斑 ----------------
inline GLuint makeCarpetTexture(int S = 512)
{
    std::vector<unsigned char> px(S * S * 3);
    for (int y = 0; y < S; y++)
    for (int x = 0; x < S; x++)
    {
        float u = (float)x / S, v = (float)y / S;   // 一张图代表 2 米

        float r = 0.385f, g = 0.355f, b = 0.285f;

        // 中等尺度斑块
        float blotch = fbmTiled(u, v, 4, 3);
        float k = 0.86f + 0.28f * blotch;

        // 高频纤维颗粒
        float fiber = (hashF(x * 3, y * 3) - 0.5f) * 0.07f;

        // 隐约的地毯织纹（周期函数）
        float weave = 0.010f * std::sin((u + v) * 2.0f * 3.14159265f * 96.0f);

        r = r * k + fiber + weave;
        g = g * k + fiber * 0.9f + weave;
        b = b * k + fiber * 0.8f + weave * 0.7f;

        int i = (y * S + x) * 3;
        px[i + 0] = (unsigned char)(clamp01(r) * 255.0f);
        px[i + 1] = (unsigned char)(clamp01(g) * 255.0f);
        px[i + 2] = (unsigned char)(clamp01(b) * 255.0f);
    }
    return uploadRGB(S, px);
}

// ---------------- 天花板：浅色瓷砖 + 网格缝 ----------------
inline GLuint makeCeilingTexture(int S = 512)
{
    std::vector<unsigned char> px(S * S * 3);
    for (int y = 0; y < S; y++)
    for (int x = 0; x < S; x++)
    {
        float u = (float)x / S, v = (float)y / S;   // 一张图代表 2 米（2x2 块 1 米瓷砖）

        float r = 0.855f, g = 0.845f, b = 0.760f;

        // 每 0.5 图宽 = 1 米的一条缝
        float gx = std::abs(std::fmod(u * 2.0f, 1.0f) - 0.5f);
        float gy = std::abs(std::fmod(v * 2.0f, 1.0f) - 0.5f);
        float lineDark = (gx > 0.482f || gy > 0.482f) ? 0.14f : 0.0f;

        // 瓷砖中心微亮、四周略暗（增加立体感）
        float tileShade = 1.0f - 0.06f * (gx + gy);

        // 轻微污点
        float spot = fbmTiled(u, v, 4, 3);
        float k = 0.94f + 0.09f * spot;

        float grain = (hashF(x, y) - 0.5f) * 0.012f;

        r = r * tileShade * k - lineDark + grain;
        g = g * tileShade * k - lineDark + grain;
        b = b * tileShade * k - lineDark * 0.95f + grain;

        int i = (y * S + x) * 3;
        px[i + 0] = (unsigned char)(clamp01(r) * 255.0f);
        px[i + 1] = (unsigned char)(clamp01(g) * 255.0f);
        px[i + 2] = (unsigned char)(clamp01(b) * 255.0f);
    }
    return uploadRGB(S, px);
}

// ---------------- 荧光灯面板：中心亮、四周渐暗 + 灯管分格 ----------------
inline GLuint makeLampTexture(int S = 256)
{
    std::vector<unsigned char> px(S * S * 3);
    for (int y = 0; y < S; y++)
    for (int x = 0; x < S; x++)
    {
        float u = (float)x / S, v = (float)y / S;
        float du = u - 0.5f, dv = v - 0.5f;
        float d = std::sqrt(du * du + dv * dv) * 2.0f;   // 0 中心 → 1 边缘

        float glow = 1.0f - 0.55f * clamp01(d * d);
        // 两根灯管的分格
        float bar = 1.0f - 0.25f * clamp01(std::abs(dv) * 4.0f - 0.55f);

        float r = 1.00f * glow * bar;
        float g = 0.985f * glow * bar;
        float b = 0.880f * glow * bar;

        // 轻微灯管颗粒感
        float grain = (hashF(x, y) - 0.5f) * 0.02f;

        int i = (y * S + x) * 3;
        px[i + 0] = (unsigned char)(clamp01(r + grain) * 255.0f);
        px[i + 1] = (unsigned char)(clamp01(g + grain) * 255.0f);
        px[i + 2] = (unsigned char)(clamp01(b + grain) * 255.0f);
    }
    return uploadRGB(S, px);
}

// 带 alpha 的软阴影/光晕贴图（用于灯具周围柔和的辉光面片）
inline GLuint makeGlowTexture(int S = 128)
{
    std::vector<unsigned char> px(S * S * 4);
    for (int y = 0; y < S; y++)
    for (int x = 0; x < S; x++)
    {
        float u = (float)x / S - 0.5f, v = (float)y / S - 0.5f;
        float d = std::sqrt(u * u + v * v) * 2.0f;
        float a = clamp01(1.0f - d);
        a = a * a;
        int i = (y * S + x) * 4;
        px[i + 0] = 255;
        px[i + 1] = 245;
        px[i + 2] = 205;
        px[i + 3] = (unsigned char)(a * 255.0f);
    }
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, S, S, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
    return tex;
}
} // namespace proc
