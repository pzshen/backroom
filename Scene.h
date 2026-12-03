// Scene.h —— 随机后室：迷宫生成（格间开口 + 墙段）、高度场、几何构建、碰撞
#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>

#include "Shader.h"

#include <vector>
#include <array>
#include <random>
#include <cmath>
#include <algorithm>

class BackroomsScene
{
public:
    static constexpr int   COLS   = 12;      // 迷宫列数
    static constexpr int   ROWS   = 12;      // 迷宫行数
    static constexpr float CELL   = 4.0f;   // 每格 4 米
    static constexpr float WALL_H = 3.0f;   // 层高
    static constexpr float RISE   = 1.25f;  // 相邻一层落差
    static constexpr float WALL_T = 0.32f;  // 墙厚

    enum Material { MAT_WALL = 0, MAT_FLOOR = 1, MAT_CEIL = 2, MAT_LAMP = 3, MAT_DARK = 4 };

    // link[4]：该格与某方向邻居之间是否有开口（0 北 1 东 2 南 3 西）
    std::vector<std::array<bool, 4>> mLink;
    std::vector<int>   mLevel;
    std::vector<float> mNodeH;

    std::vector<glm::vec3> mLights;
    std::vector<glm::vec3> mCells;

    glm::ivec2 mStartCell{0, 0};
    int        mStartDir = 0;
    glm::vec3  mSilhouettePos{0.0f};
    bool       mHasSilhouette = false;
    unsigned int mSeed = 0;
    int        mRampCount = 0;
    int        mWallSegCount = 0;

    inline static constexpr int DX[4] = {0, 1, 0, -1};
    inline static constexpr int DZ[4] = {-1, 0, 1, 0};

    // ---------------- 生成 ----------------
    void generate(unsigned int seed)
    {
        mSeed = seed;
        std::mt19937 rng(seed);
        const int N = COLS * ROWS;

        mLink.assign(N, {false, false, false, false});
        mLevel.assign(N, 0);
        mLights.clear();
        mCells.clear();
        mRampCount = 0;
        mWallSegCount = 0;

        // 1) DFS 打通：生成树 => 全图连通、有分支、多转角
        int start = (int)(rng() % N);
        mStartCell = glm::ivec2(start % COLS, start / COLS);

        std::vector<int> stack;
        std::vector<bool> visited(N, false);
        stack.push_back(start);
        visited[start] = true;

        while (!stack.empty())
        {
            int cur = stack.back();
            int cx = cur % COLS, cz = cur / COLS;

            int candD[4], nc = 0;
            for (int d = 0; d < 4; d++)
            {
                int nx = cx + DX[d], nz = cz + DZ[d];
                if (nx < 0 || nz < 0 || nx >= COLS || nz >= ROWS) continue;
                if (!visited[nz * COLS + nx]) candD[nc++] = d;
            }
            if (nc == 0) { stack.pop_back(); continue; }

            int d = candD[rng() % nc];
            int ni = (cz + DZ[d]) * COLS + (cx + DX[d]);
            visited[ni] = true;
            carve(cur, d);
            stack.push_back(ni);
        }

        // 出生朝向：挑一条最长的直走廊，玩家一睁眼就是深长的通道
        {
            int bestD = 0, bestLen = -1;
            for (int d = 0; d < 4; d++)
            {
                if (!linkAt(start, d)) continue;
                int cx = mStartCell.x, cz = mStartCell.y, len = 0;
                while (true)
                {
                    int nx = cx + DX[d], nz = cz + DZ[d];
                    if (nx < 0 || nz < 0 || nx >= COLS || nz >= ROWS) break;
                    if (!linkAt(cz * COLS + cx, d)) break;
                    cx = nx; cz = nz; len++;
                }
                if (len > bestLen) { bestLen = len; bestD = d; }
            }
            mStartDir = bestD;
        }

        // 2) 再随机打通一部分（环路，避免走廊走死）
        for (int c = 0; c < N; c++)
        {
            int cx = c % COLS, cz = c / COLS;
            for (int d = 0; d < 4; d++)
            {
                int nx = cx + DX[d], nz = cz + DZ[d];
                if (nx < 0 || nz < 0 || nx >= COLS || nz >= ROWS) continue;
                if (linkAt(c, d)) continue;
                if ((rng() % 100) < 15) carve(c, d);
            }
        }

        // 3) 层高沿开口网络传播：部分开口是坡，其余是平地
        std::vector<bool> assigned(N, false);
        std::vector<int> queue{start};
        assigned[start] = true;

        for (size_t qi = 0; qi < queue.size(); qi++)
        {
            int cur = queue[qi];
            int cx = cur % COLS, cz = cur / COLS;
            for (int d = 0; d < 4; d++)
            {
                if (!linkAt(cur, d)) continue;
                int ni = (cz + DZ[d]) * COLS + (cx + DX[d]);
                if (assigned[ni]) continue;

                bool ramp = (mRampCount < 5) && (((rng() % 100) < 9) || (mRampCount == 0 && (rng() % 3) == 0));
                int step = 0;
                if (ramp) { step = (rng() % 2) ? 1 : -1; mRampCount++; }

                mLevel[ni] = std::max(-2, std::min(2, mLevel[cur] + step));
                assigned[ni] = true;
                queue.push_back(ni);
            }
        }

        // 4) 节点高度场：相邻格层高平均值 => 地面连续、四角共享 => 无裂缝
        mNodeH.assign((ROWS + 1) * (COLS + 1), 0.0f);
        for (int nz = 0; nz <= ROWS; nz++)
        for (int nx = 0; nx <= COLS; nx++)
        {
            float sum = 0.0f;
            int cnt = 0;
            for (int dz = -1; dz <= 0; dz++)
            for (int dx = -1; dx <= 0; dx++)
            {
                int cx = nx + dx, cz = nz + dz;
                if (cx < 0 || cz < 0 || cx >= COLS || cz >= ROWS) continue;
                sum += (float)mLevel[cz * COLS + cx];
                cnt++;
            }
            mNodeH[nz * (COLS + 1) + nx] = (sum / (float)cnt) * RISE;
        }

        // 5) 格中心与灯具
        for (int cz = 0; cz < ROWS; cz++)
        for (int cx = 0; cx < COLS; cx++)
        {
            glm::vec3 c(cx * CELL + CELL * 0.5f, 0.0f, cz * CELL + CELL * 0.5f);
            c.y = heightAt(c.x, c.z);
            mCells.push_back(c);
            mLights.push_back(glm::vec3(c.x, c.y + WALL_H - 0.12f, c.z));
        }

        // 6) 低恐：远处一个静止的黑色剪影
        mHasSilhouette = false;
        glm::vec3 sc = cellCenterWorld(mStartCell.x, mStartCell.y);
        for (const auto& c : mCells)
        {
            if (glm::length(glm::vec2(c.x - sc.x, c.z - sc.z)) > 18.0f)
            {
                mSilhouettePos = c;
                mHasSilhouette = true;
                break;
            }
        }

        buildGeometry();
    }

    // ---------------- 查询 ----------------
    bool linkAt(int cell, int d) const { return mLink[cell][d]; }

    float nodeHeight(int nx, int nz) const
    {
        nx = std::max(0, std::min(COLS, nx));
        nz = std::max(0, std::min(ROWS, nz));
        return mNodeH[nz * (COLS + 1) + nx];
    }

    // 与地板三角形一致的插值（脚下高度 == 看到的地面）
    float heightAt(float x, float z) const
    {
        int cx = (int)std::floor(x / CELL);
        int cz = (int)std::floor(z / CELL);
        cx = std::max(0, std::min(COLS - 1, cx));
        cz = std::max(0, std::min(ROWS - 1, cz));

        float u = (x - cx * CELL) / CELL;
        float v = (z - cz * CELL) / CELL;

        float h00 = nodeHeight(cx, cz), h10 = nodeHeight(cx + 1, cz);
        float h01 = nodeHeight(cx, cz + 1), h11 = nodeHeight(cx + 1, cz + 1);

        if (u >= v) return h00 + u * (h10 - h00) + v * (h11 - h10);
        return h00 + u * (h11 - h01) + v * (h01 - h00);
    }

    glm::vec3 cellCenterWorld(int cx, int cz) const
    {
        glm::vec3 c(cx * CELL + CELL * 0.5f, 0.0f, cz * CELL + CELL * 0.5f);
        c.y = heightAt(c.x, c.z);
        return c;
    }

    // ---------------- 碰撞 ----------------
    bool canOccupy(float x, float z, float radius) const
    {
        if (x < 0.0f || z < 0.0f || x > COLS * CELL || z > ROWS * CELL) return false;

        int cx = std::max(0, std::min(COLS - 1, (int)std::floor(x / CELL)));
        int cz = std::max(0, std::min(ROWS - 1, (int)std::floor(z / CELL)));
        int c = cz * COLS + cx;

        // 没开口的边就是墙：身体与墙面保持 radius 距离
        if (!mLink[c][0] && (z - cz * CELL) < radius) return false;
        if (!mLink[c][2] && ((cz + 1) * CELL - z) < radius) return false;
        if (!mLink[c][3] && (x - cx * CELL) < radius) return false;
        if (!mLink[c][1] && ((cx + 1) * CELL - x) < radius) return false;
        return true;
    }

    // 带子步的移动，避免一帧穿过多段墙
    bool tryMove(glm::vec3& pos, const glm::vec3& delta, float radius) const
    {
        float len = glm::length(delta);
        int steps = std::max(1, (int)std::ceil(len / 0.08f));
        glm::vec3 step = delta / (float)steps;
        bool moved = false;
        for (int i = 0; i < steps; i++)
        {
            float nx = pos.x + step.x;
            if (canOccupy(nx, pos.z, radius)) { pos.x = nx; moved = true; }
            float nz = pos.z + step.z;
            if (canOccupy(pos.x, nz, radius)) { pos.z = nz; moved = true; }
        }
        return moved;
    }

    // ---------------- 几何 ----------------
    void buildGeometry()
    {
        mFloor.clear(); mCeil.clear(); mWall.clear(); mLamp.clear();
        mWallSegCount = 0;

        for (int cz = 0; cz < ROWS; cz++)
        for (int cx = 0; cx < COLS; cx++)
        {
            int c = cz * COLS + cx;
            addFloorCell(cx, cz);
            addCeilCell(cx, cz);
            addLampCell(cx, cz);

            // 每条未开通的边画一段墙；为避免重复，朝北/朝西的边由本格负责，
            // 最东/最南的地图边界由边上的格子补上
            if (!mLink[c][0]) { addWallSegment(cx, cz, 0); mWallSegCount++; }
            if (!mLink[c][3]) { addWallSegment(cx, cz, 3); mWallSegCount++; }
            if (cx == COLS - 1 && !mLink[c][1]) { addWallSegment(cx, cz, 1); mWallSegCount++; }
            if (cz == ROWS - 1 && !mLink[c][2]) { addWallSegment(cx, cz, 2); mWallSegCount++; }
        }

        mVertexData.clear();
        mVertexData.insert(mVertexData.end(), mFloor.begin(), mFloor.end());
        mFloorOffset = 0; mFloorCount = (int)(mFloor.size() / 8);
        mVertexData.insert(mVertexData.end(), mCeil.begin(), mCeil.end());
        mCeilOffset = mFloorCount; mCeilCount = (int)(mCeil.size() / 8);
        mVertexData.insert(mVertexData.end(), mWall.begin(), mWall.end());
        mWallOffset = mCeilOffset + mCeilCount; mWallCount = (int)(mWall.size() / 8);
        mVertexData.insert(mVertexData.end(), mLamp.begin(), mLamp.end());
        mLampOffset = mWallOffset + mWallCount; mLampCount = (int)(mLamp.size() / 8);

        if (mVAO == 0) { glGenVertexArrays(1, &mVAO); glGenBuffers(1, &mVBO); }
        glBindVertexArray(mVAO);
        glBindBuffer(GL_ARRAY_BUFFER, mVBO);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(mVertexData.size() * sizeof(float)),
                     mVertexData.data(), GL_STATIC_DRAW);

        GLsizei stride = 8 * sizeof(float);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));
        glBindVertexArray(0);
    }

    void draw(Shader& sh)
    {
        glBindVertexArray(mVAO);
        glDisable(GL_CULL_FACE);

        sh.setInt("uMaterial", MAT_FLOOR);
        glDrawArrays(GL_TRIANGLES, mFloorOffset, mFloorCount);
        sh.setInt("uMaterial", MAT_CEIL);
        glDrawArrays(GL_TRIANGLES, mCeilOffset, mCeilCount);
        sh.setInt("uMaterial", MAT_WALL);
        glDrawArrays(GL_TRIANGLES, mWallOffset, mWallCount);
        sh.setInt("uMaterial", MAT_LAMP);
        glDrawArrays(GL_TRIANGLES, mLampOffset, mLampCount);

        glBindVertexArray(0);
    }

    void drawSilhouette(Shader& sh, const glm::vec3& cameraPos)
    {
        if (!mHasSilhouette) return;
        glm::vec3 c = mSilhouettePos;
        float dist = glm::length(glm::vec2(cameraPos.x - c.x, cameraPos.z - c.z));
        float scale = glm::clamp((dist - 4.0f) / 6.0f, 0.0f, 1.0f);
        if (scale <= 0.01f) return;

        glm::vec3 toCam(cameraPos.x - c.x, 0.0f, cameraPos.z - c.z);
        if (glm::length(toCam) < 0.001f) return;
        toCam = glm::normalize(toCam);
        glm::vec3 right = glm::normalize(glm::cross(glm::vec3(0, 1, 0), toCam));

        float h = 1.78f * scale, w = 0.55f * scale;
        glm::vec3 base(c.x, c.y, c.z);
        glm::vec3 bl = base - right * w * 0.5f;
        glm::vec3 br = base + right * w * 0.5f;
        glm::vec3 tl = bl + glm::vec3(0, h, 0);
        glm::vec3 tr = br + glm::vec3(0, h, 0);

        std::vector<float> v;
        auto push = [&](glm::vec3 p, glm::vec2 uv) {
            v.insert(v.end(), {p.x, p.y, p.z, -toCam.x, 0.0f, -toCam.z, uv.x, uv.y});
        };
        push(bl, {0, 0}); push(br, {1, 0}); push(tr, {1, 1});
        push(bl, {0, 0}); push(tr, {1, 1}); push(tl, {0, 1});

        if (mSilVAO == 0) { glGenVertexArrays(1, &mSilVAO); glGenBuffers(1, &mSilVBO); }
        glBindVertexArray(mSilVAO);
        glBindBuffer(GL_ARRAY_BUFFER, mSilVBO);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(v.size() * sizeof(float)), v.data(), GL_DYNAMIC_DRAW);
        GLsizei stride = 8 * sizeof(float);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));

        sh.setInt("uMaterial", MAT_DARK);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);
    }

    void nearestLights(const glm::vec3& p, int n, std::vector<glm::vec3>& out) const
    {
        out.clear();
        std::vector<std::pair<float, int>> d;
        d.reserve(mLights.size());
        for (int i = 0; i < (int)mLights.size(); i++) d.push_back({glm::distance(p, mLights[i]), i});
        n = std::min(n, (int)d.size());
        std::partial_sort(d.begin(), d.begin() + n, d.end());
        for (int i = 0; i < n; i++) out.push_back(mLights[d[i].second]);
    }

private:
    std::vector<float> mFloor, mCeil, mWall, mLamp, mVertexData;
    GLuint mVAO = 0, mVBO = 0, mSilVAO = 0, mSilVBO = 0;
    int mFloorOffset = 0, mFloorCount = 0;
    int mCeilOffset = 0, mCeilCount = 0;
    int mWallOffset = 0, mWallCount = 0;
    int mLampOffset = 0, mLampCount = 0;

    void carve(int cell, int d)
    {
        int cx = cell % COLS, cz = cell / COLS;
        int nx = cx + DX[d], nz = cz + DZ[d];
        int nd = (d + 2) % 4;
        mLink[cell][d] = true;
        mLink[nz * COLS + nx][nd] = true;
    }

    glm::vec2 uv2(float x, float z) const { return glm::vec2(x / 2.0f, z / 2.0f); }

    static void tri(std::vector<float>& buf, const glm::vec3& a, const glm::vec3& b,
                    const glm::vec3& c, const glm::vec3& n,
                    const glm::vec2& ua, const glm::vec2& ub, const glm::vec2& uc)
    {
        buf.insert(buf.end(), {a.x, a.y, a.z, n.x, n.y, n.z, ua.x, ua.y});
        buf.insert(buf.end(), {b.x, b.y, b.z, n.x, n.y, n.z, ub.x, ub.y});
        buf.insert(buf.end(), {c.x, c.y, c.z, n.x, n.y, n.z, uc.x, uc.y});
    }

    void quad(std::vector<float>& buf, const glm::vec3& p0, const glm::vec3& p1,
              const glm::vec3& p2, const glm::vec3& p3, const glm::vec3& n,
              const glm::vec2& u0, const glm::vec2& u1, const glm::vec2& u2, const glm::vec2& u3)
    {
        tri(buf, p0, p1, p2, n, u0, u1, u2);
        tri(buf, p0, p2, p3, n, u0, u2, u3);
    }

    void addFloorCell(int cx, int cz)
    {
        float x0 = cx * CELL, x1 = (cx + 1) * CELL;
        float z0 = cz * CELL, z1 = (cz + 1) * CELL;
        float h00 = nodeHeight(cx, cz), h10 = nodeHeight(cx + 1, cz);
        float h01 = nodeHeight(cx, cz + 1), h11 = nodeHeight(cx + 1, cz + 1);

        glm::vec3 p00(x0, h00, z0), p10(x1, h10, z0), p11(x1, h11, z1), p01(x0, h01, z1);
        glm::vec3 n(0, 1, 0);
        glm::vec2 u00 = uv2(x0, z0), u10 = uv2(x1, z0), u11 = uv2(x1, z1), u01 = uv2(x0, z1);
        quad(mFloor, p00, p01, p11, p10, n, u00, u01, u11, u10);
    }

    void addCeilCell(int cx, int cz)
    {
        float x0 = cx * CELL, x1 = (cx + 1) * CELL;
        float z0 = cz * CELL, z1 = (cz + 1) * CELL;
        float h00 = nodeHeight(cx, cz) + WALL_H, h10 = nodeHeight(cx + 1, cz) + WALL_H;
        float h01 = nodeHeight(cx, cz + 1) + WALL_H, h11 = nodeHeight(cx + 1, cz + 1) + WALL_H;

        glm::vec3 p00(x0, h00, z0), p10(x1, h10, z0), p11(x1, h11, z1), p01(x0, h01, z1);
        glm::vec3 n(0, -1, 0);
        glm::vec2 u00 = uv2(x0, z0), u10 = uv2(x1, z0), u11 = uv2(x1, z1), u01 = uv2(x0, z1);
        quad(mCeil, p00, p10, p11, p01, n, u00, u10, u11, u01);
    }

    void addLampCell(int cx, int cz)
    {
        float cxm = cx * CELL + CELL * 0.5f;
        float czm = cz * CELL + CELL * 0.5f;
        float hw = 0.85f, hd = 0.32f;
        // 四个角各自贴合天花板高度，灯板与倾斜的天花板平行
        float h0 = heightAt(cxm - hw, czm - hd) + WALL_H - 0.05f;
        float h1 = heightAt(cxm + hw, czm - hd) + WALL_H - 0.05f;
        float h2 = heightAt(cxm + hw, czm + hd) + WALL_H - 0.05f;
        float h3 = heightAt(cxm - hw, czm + hd) + WALL_H - 0.05f;
        glm::vec3 p0(cxm - hw, h0, czm - hd), p1(cxm + hw, h1, czm - hd);
        glm::vec3 p2(cxm + hw, h2, czm + hd), p3(cxm - hw, h3, czm + hd);
        glm::vec3 n(0, -1, 0);
        tri(mLamp, p0, p2, p1, n, {0, 1}, {1, 0}, {1, 1});
        tri(mLamp, p0, p3, p2, n, {0, 1}, {0, 0}, {1, 0});
    }

    // 墙段：沿格子边的一段竖直厚板（六面盒），高度跟随两侧地面与天花板
    void addWallSegment(int cx, int cz, int dir)
    {
        float x0 = cx * CELL, x1 = (cx + 1) * CELL;
        float z0 = cz * CELL, z1 = (cz + 1) * CELL;
        float hA = nodeHeight(cx, cz), hB = nodeHeight(cx + 1, cz);
        float hC = nodeHeight(cx, cz + 1), hD = nodeHeight(cx + 1, cz + 1);

        float bx0, bx1, bz0, bz1, yb, yt;

        if (dir == 0 || dir == 2)
        {
            float zline = (dir == 0) ? z0 : z1;
            bz0 = zline - WALL_T * 0.5f; bz1 = zline + WALL_T * 0.5f;
            bx0 = x0; bx1 = x1;
            float a = (dir == 0) ? hA : hC;
            float b = (dir == 0) ? hB : hD;
            yb = std::min(a, b) - 0.45f;
            yt = std::max(a, b) + WALL_H;
        }
        else
        {
            float xline = (dir == 3) ? x0 : x1;
            bx0 = xline - WALL_T * 0.5f; bx1 = xline + WALL_T * 0.5f;
            bz0 = z0; bz1 = z1;
            float a = (dir == 3) ? hA : hB;
            float b = (dir == 3) ? hC : hD;
            yb = std::min(a, b) - 0.45f;
            yt = std::max(a, b) + WALL_H;
        }

        addBox(bx0, yb, bz0, bx1, yt, bz1);
    }

    // 轴对齐盒子的五个面（底面被地板挡住，省略），UV 按世界坐标平铺
    void addBox(float x0, float y0, float z0, float x1, float y1, float z1)
    {
        quad(mWall, {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, {0, 0, 1},
             uv2(x0, z1), uv2(x1, z1), glm::vec2(x1 / 2.0f, y1 / 2.0f), glm::vec2(x0 / 2.0f, y1 / 2.0f));
        quad(mWall, {x1, y0, z0}, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0}, {0, 0, -1},
             uv2(x1, z0), uv2(x0, z0), glm::vec2(x0 / 2.0f, y1 / 2.0f), glm::vec2(x1 / 2.0f, y1 / 2.0f));
        quad(mWall, {x1, y0, z1}, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, {1, 0, 0},
             uv2(x1, z1), uv2(x1, z0), glm::vec2(x1 / 2.0f, y1 / 2.0f), glm::vec2(x1 / 2.0f, y1 / 2.0f));
        quad(mWall, {x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0}, {-1, 0, 0},
             uv2(x0, z0), uv2(x0, z1), glm::vec2(x0 / 2.0f, y1 / 2.0f), glm::vec2(x0 / 2.0f, y1 / 2.0f));
        quad(mWall, {x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {x0, y1, z0}, {0, 1, 0},
             uv2(x0, z1), uv2(x1, z1), uv2(x1, z0), uv2(x0, z0));
    }
};
