// validate.cpp —— 场景自检工具（不参与提交运行，仅用于验证硬性约束）
// 校验：连通性 / 分支 / 坡道 / 高度连续 / 碰撞不出界 / 眼高低于天花板
#define GLFW_INCLUDE_NONE
#include <glad/gl.h>
#include <GLFW/glfw3.h>

#include <cstdio>
#include <random>
#include <queue>
#include <cmath>
#include "Scene.h"
#include "Camera.h"

int main()
{
    if (!glfwInit()) return -1;
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* w = glfwCreateWindow(64, 64, "validate", nullptr, nullptr);
    if (!w) return -1;
    glfwMakeContextCurrent(w);
    if (!gladLoadGL((GLADloadfunc)glfwGetProcAddress)) return -1;

    BackroomsScene scene;
    Camera cam;
    int failTotal = 0;
    const int SEEDS = 60;

    for (int seed = 1; seed <= SEEDS; seed++)
    {
        scene.generate((unsigned)seed * 2654435761u);
        int fail = 0;

        // 1) 连通性：从起点 BFS，所有格都应可达（12x12=144 格）
        const int N = BackroomsScene::COLS * BackroomsScene::ROWS;
        std::vector<bool> reach(N, false);
        std::queue<int> q;
        int s = scene.mStartCell.y * BackroomsScene::COLS + scene.mStartCell.x;
        reach[s] = true; q.push(s);
        int visitedCount = 1, branchCells = 0, rampEdges = 0, corridorRuns = 0;

        while (!q.empty())
        {
            int c = q.front(); q.pop();
            int cx = c % BackroomsScene::COLS, cz = c / BackroomsScene::COLS;
            int deg = 0;
            for (int d = 0; d < 4; d++)
            {
                if (!scene.linkAt(c, d)) continue;
                deg++;
                int ni = (cz + BackroomsScene::DZ[d]) * BackroomsScene::COLS + (cx + BackroomsScene::DX[d]);
                if (scene.mLevel[ni] != scene.mLevel[c]) rampEdges++;
                if (!reach[ni]) { reach[ni] = true; visitedCount++; q.push(ni); }
            }
            if (deg >= 3) branchCells++;
            // 走廊段：南北向或东西向连续开口 >= 2 的直段计数（粗略统计）
            if ((scene.linkAt(c, 0) && scene.linkAt(c, 2)) ||
                (scene.linkAt(c, 1) && scene.linkAt(c, 3))) corridorRuns++;
        }
        if (visitedCount != N) { fail++; std::printf("seed %d: 连通性失败 %d/%d\n", seed, visitedCount, N); }
        if (branchCells < 1)   { fail++; std::printf("seed %d: 无分支\n", seed); }
        if (rampEdges < 2)     { fail++; std::printf("seed %d: 无坡道 (rampEdges=%d)\n", seed, rampEdges); }
        if (corridorRuns < 6)  { fail++; std::printf("seed %d: 走廊直段不足 (%d)\n", seed, corridorRuns); }

        // 2) 高度连续性：跨格边界两侧 heightAt 差值应 < 1cm
        std::mt19937 rng(seed);
        for (int t = 0; t < 400; t++)
        {
            float x = 0.5f + (rng() % 10000) / 10000.0f * (BackroomsScene::COLS * BackroomsScene::CELL - 1.0f);
            float z = 0.5f + (rng() % 10000) / 10000.0f * (BackroomsScene::ROWS * BackroomsScene::CELL - 1.0f);
            float h1 = scene.heightAt(x, z);
            float h2 = scene.heightAt(x + 0.002f, z);
            float h3 = scene.heightAt(x, z + 0.002f);
            if (std::fabs(h1 - h2) > 0.01f || std::fabs(h1 - h3) > 0.01f)
            { fail++; std::printf("seed %d: 高度不连续 @(%f,%f)\n", seed, x, z); break; }
        }

        // 3) 随机游走 20000 步：不出界、不穿墙、眼高低于天花板、脚贴地
        cam.Reset(scene.cellCenterWorld(scene.mStartCell.x, scene.mStartCell.y), 0.0f);
        bool walkFail = false;
        for (int t = 0; t < 20000; t++)
        {
            float ang = (rng() % 6283) / 1000.0f;
            glm::vec3 delta(std::cos(ang) * 0.25f, 0, std::sin(ang) * 0.25f);
            scene.tryMove(cam.Position, delta, 0.36f);
            cam.Position.y = scene.heightAt(cam.Position.x, cam.Position.z) + cam.EyeHeight;

            if (!scene.canOccupy(cam.Position.x, cam.Position.z, 0.35f)) { walkFail = true; break; }
            float ground = scene.heightAt(cam.Position.x, cam.Position.z);
            if (cam.Position.y > ground + BackroomsScene::WALL_H - 0.1f) { walkFail = true; break; }
            if (cam.Position.y < ground) { walkFail = true; break; }
        }
        if (walkFail) { fail++; std::printf("seed %d: 随机游走越界/穿模\n", seed); }

        failTotal += fail;
    }

    std::printf("\n==== 自检结果：%d 个种子，%s（失败项 %d）====\n",
                SEEDS, failTotal == 0 ? "全部通过" : "存在失败", failTotal);
    glfwTerminate();
    return failTotal == 0 ? 0 : 1;
}
