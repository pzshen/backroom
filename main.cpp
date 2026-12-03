// main.cpp —— 第一视角「后室」低恐场景（OpenGL 3.3 + GLFW + GLAD + GLM）
//
// 说明：
//   * 场景几何、纹理全部由代码/算法在运行时生成，不加载任何外部图片、模型、音频
//   * 顶点/片元着色器在运行时从 shaders/*.vert / *.frag 读盘编译
//   * 窗口标题每 0.25 秒刷新 FPS 与相机坐标；右上角为俯视小地图
//
// 操作：WASD 移动，Shift 加速，鼠标转向，R 重新生成布局，Esc 退出

#define GLFW_INCLUDE_NONE
#include <glad/gl.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cmath>
#include <vector>
#include <string>

#include "Shader.h"
#include "Camera.h"
#include "Scene.h"
#include "Textures.h"

// ---------------- 窗口与全局对象 ----------------
static int gWidth = 1280, gHeight = 720;
static Camera gCamera;
static BackroomsScene gScene;
static bool gMouseFirst = true;

// ---------------- HUD 顶点 ----------------
struct HudVert
{
    float x, y;
    float r, g, b, a;
};

static void pushTri(std::vector<HudVert>& out, float x0, float y0, float x1, float y1,
                    float x2, float y2, glm::vec4 c)
{
    out.push_back({x0, y0, c.r, c.g, c.b, c.a});
    out.push_back({x1, y1, c.r, c.g, c.b, c.a});
    out.push_back({x2, y2, c.r, c.g, c.b, c.a});
}

static void pushQuad(std::vector<HudVert>& out, float x, float y, float w, float h, glm::vec4 c)
{
    pushTri(out, x, y, x + w, y, x + w, y + h, c);
    pushTri(out, x, y, x + w, y + h, x, y + h, c);
}

// ---------------- 着色器路径解析 ----------------
static std::string resolveShader(const char* file)
{
    std::string candidates[] = {
        std::string("shaders/") + file,
        std::string("./shaders/") + file,
        std::string("../shaders/") + file,
        std::string("/shaders/") + file
    };
    for (const auto& path : candidates)
    {
        FILE* f = std::fopen(path.c_str(), "rb");
        if (f) { std::fclose(f); return path; }
    }
    return candidates[0];
}

static void framebufferCallback(GLFWwindow*, int w, int h)
{
    gWidth = (w > 1) ? w : 1;
    gHeight = (h > 1) ? h : 1;
    glViewport(0, 0, gWidth, gHeight);
}

// ---------------- 小地图 ----------------
static void buildMinimap(std::vector<HudVert>& verts)
{
    const float cellPx = 15.0f;
    float mmW = BackroomsScene::COLS * cellPx;
    float mmH = BackroomsScene::ROWS * cellPx;
    float mmX = (float)gWidth - mmW - 22.0f;
    float mmY = 22.0f;

    pushQuad(verts, mmX - 6, mmY - 6, mmW + 12, mmH + 12, glm::vec4(0.03f, 0.03f, 0.03f, 0.65f));

    const float t = 2.0f;   // 墙线粗细

    for (int cz = 0; cz < BackroomsScene::ROWS; cz++)
    for (int cx = 0; cx < BackroomsScene::COLS; cx++)
    {
        int c = cz * BackroomsScene::COLS + cx;
        float px = mmX + cx * cellPx;
        float py = mmY + cz * cellPx;

        float lv = (float)gScene.mLevel[c] * 0.09f;
        pushQuad(verts, px + 1, py + 1, cellPx - 2, cellPx - 2,
                 glm::vec4(0.68f + lv, 0.66f + lv, 0.40f + lv, 0.92f));

        glm::vec4 wallc(0.08f, 0.08f, 0.08f, 0.95f);
        if (!gScene.linkAt(c, 0)) pushQuad(verts, px, py, cellPx, t, wallc);
        if (!gScene.linkAt(c, 3)) pushQuad(verts, px, py, t, cellPx, wallc);
        if (cx == BackroomsScene::COLS - 1 && !gScene.linkAt(c, 1))
            pushQuad(verts, px + cellPx - t, py, t, cellPx, wallc);
        if (cz == BackroomsScene::ROWS - 1 && !gScene.linkAt(c, 2))
            pushQuad(verts, px, py + cellPx - t, cellPx, t, wallc);
    }

    // 玩家：白点 + 朝向三角
    float sx = mmX + gCamera.Position.x / (BackroomsScene::COLS * BackroomsScene::CELL) * mmW;
    float sy = mmY + gCamera.Position.z / (BackroomsScene::ROWS * BackroomsScene::CELL) * mmH;
    glm::vec2 h = gCamera.heading();
    glm::vec2 rt(-h.y, h.x);
    float len = 7.0f;
    pushTri(verts,
            sx + h.x * len, sy + h.y * len,
            sx - h.x * 3.0f + rt.x * 4.0f, sy - h.y * 3.0f + rt.y * 4.0f,
            sx - h.x * 3.0f - rt.x * 4.0f, sy - h.y * 3.0f - rt.y * 4.0f,
            glm::vec4(0.97f, 0.97f, 0.88f, 1.0f));
    float d = 2.0f;
    pushQuad(verts, sx - d, sy - d, d * 2, d * 2, glm::vec4(1.0f, 1.0f, 1.0f, 1.0f));
}

// ---------------- 主函数 ----------------
int main(int argc, char** argv)
{
    glfwSetErrorCallback([](int code, const char* desc) {
        std::fprintf(stderr, "[GLFW] %d: %s\n", code, desc);
    });

    if (!glfwInit()) { std::fprintf(stderr, "GLFW 初始化失败\n"); return -1; }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
    glfwWindowHint(GLFW_SAMPLES, 4);

    GLFWwindow* window = glfwCreateWindow(gWidth, gHeight, "Backrooms", nullptr, nullptr);
    if (!window) { std::fprintf(stderr, "创建窗口失败\n"); glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);

    if (!gladLoadGL((GLADloadfunc)glfwGetProcAddress))
    {
        std::fprintf(stderr, "GLAD 加载 OpenGL 失败\n");
        return -1;
    }
    std::printf("OpenGL 版本: %s\n", glGetString(GL_VERSION));

    glfwSwapInterval(1);
    glfwSetFramebufferSizeCallback(window, framebufferCallback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    if (glfwRawMouseMotionSupported()) glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);

    // ---- 着色器（运行时读盘编译）----
    Shader sceneShader(resolveShader("scene.vert").c_str(), resolveShader("scene.frag").c_str());
    Shader hudShader(resolveShader("hud.vert").c_str(), resolveShader("hud.frag").c_str());

    // ---- 程序化纹理 ----
    GLuint texWall  = proc::makeWallTexture(512);
    GLuint texFloor = proc::makeCarpetTexture(512);
    GLuint texCeil  = proc::makeCeilingTexture(512);
    GLuint texLamp  = proc::makeLampTexture(256);

    // ---- 场景 ----
    srand((unsigned)time(nullptr));
    unsigned int seed = (unsigned int)time(nullptr) * 7919u + (unsigned int)(rand() % 1000);
    if (argc > 1) seed = (unsigned int)std::atoi(argv[1]);   // 可执行文件 种子号，便于复现布局
    gScene.generate(seed);

    gCamera.Reset(gScene.cellCenterWorld(gScene.mStartCell.x, gScene.mStartCell.y),
                  -90.0f + gScene.mStartDir * 90.0f);

    std::fflush(stdout);
    std::printf("场景种子: %u | 格子: %d x %d | 墙段: %d | 坡道: %d | 灯具: %d\n",
                gScene.mSeed, BackroomsScene::COLS, BackroomsScene::ROWS,
                gScene.mWallSegCount, gScene.mRampCount, (int)gScene.mLights.size());
    std::fflush(stdout);

    // ---- HUD 缓冲 ----
    GLuint hudVAO = 0, hudVBO = 0;
    glGenVertexArrays(1, &hudVAO);
    glGenBuffers(1, &hudVBO);
    glBindVertexArray(hudVAO);
    glBindBuffer(GL_ARRAY_BUFFER, hudVBO);
    glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(HudVert), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(HudVert), (void*)(2 * sizeof(float)));
    glBindVertexArray(0);

    // ---- 渲染状态 ----
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);

    const glm::vec3 fogColor(0.50f, 0.465f, 0.33f);
    const glm::vec3 lightColor(1.0f, 0.965f, 0.83f);
    const float playerRadius = 0.36f;

    // FPS / 标题刷新
    double titleTimer = 0.0;
    int frameCount = 0;
    float titleFps = 0.0f;

    // 走路晃动
    float walkPhase = 0.0f;

    float last = (float)glfwGetTime();

    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        float now = (float)glfwGetTime();
        float dt = now - last;
        last = now;
        if (dt > 0.05f) dt = 0.05f;   // 防止卡顿导致穿墙

        // ---------- 鼠标视角：每帧回到窗口中心，用偏移量转向 ----------
        {
            double mx = 0.0, my = 0.0;
            glfwGetCursorPos(window, &mx, &my);
            double cx = gWidth * 0.5, cy = gHeight * 0.5;
            float mdx = (float)(mx - cx), mdy = (float)(my - cy);
            if (!gMouseFirst && std::fabs(mdx) < gWidth * 0.25f && std::fabs(mdy) < gHeight * 0.25f)
                gCamera.processMouseMovement(mdx, mdy);
            gMouseFirst = false;
            glfwSetCursorPos(window, cx, cy);
        }

        // ---------- 输入与移动 ----------
        bool w = glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS;
        bool s = glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS;
        bool a = glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS;
        bool d = glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS;
        bool sprint = glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
                      glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;

        glm::vec3 delta = gCamera.moveDelta(w, s, a, d, dt, sprint);

        // 带碰撞的分轴移动：走到墙前会被挡住，可以沿墙滑行
        glm::vec3 p = gCamera.Position;
        bool moved = gScene.tryMove(p, delta, playerRadius);

        // 跟随地形高度（眼睛 = 地面 + 眼高），不会掉出地面也不会钻进天花板
        float ground = gScene.heightAt(p.x, p.z);
        if (moved) walkPhase += dt * (sprint ? 11.0f : 7.5f);
        float bob = moved ? std::sin(walkPhase) * 0.022f : 0.0f;
        p.y = ground + gCamera.EyeHeight + bob;
        gCamera.Position = p;

        if (glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS)
        {
            unsigned int seed = (unsigned int)time(nullptr) * 7919u + (unsigned int)(rand() % 1000) + 1u;
            gScene.generate(seed);
            gCamera.Reset(gScene.cellCenterWorld(gScene.mStartCell.x, gScene.mStartCell.y),
                          -90.0f + gScene.mStartDir * 90.0f);
            gMouseFirst = true;
            std::printf("重新生成 | 种子: %u | 墙段: %d | 坡道: %d\n",
                        gScene.mSeed, gScene.mWallSegCount, gScene.mRampCount);
            std::fflush(stdout);
        }
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) break;

        // ---------- 光照：取离相机最近的 8 个荧光灯 ----------
        std::vector<glm::vec3> lights;
        gScene.nearestLights(gCamera.Position, 8, lights);

        float intensities[8];
        for (int i = 0; i < (int)lights.size(); i++)
        {
            // 缓慢的呼吸式闪烁（局部、幅度小，不会出现全屏强闪）
            float f = 1.0f + 0.055f * std::sin(now * 0.9f + i * 1.7f)
                      + 0.025f * std::sin(now * 2.3f + i * 4.1f);
            intensities[i] = 0.62f * f;
        }

        // ---------- 绘制 ----------
        glClearColor(fogColor.r, fogColor.g, fogColor.b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glm::mat4 view = gCamera.viewMatrix();
        glm::mat4 proj = gCamera.projectionMatrix((float)gWidth / (float)gHeight);

        sceneShader.use();
        sceneShader.setMat4("uModel", glm::mat4(1.0f));
        sceneShader.setMat4("uView", view);
        sceneShader.setMat4("uProjection", proj);

        sceneShader.setVec3("uViewPos", gCamera.Position);
        sceneShader.setVec3("uFogColor", fogColor);
        sceneShader.setFloat("uFogStart", 4.0f);
        sceneShader.setFloat("uFogEnd", 28.0f);
        sceneShader.setFloat("uAmbient", 0.13f);

        sceneShader.setInt("uLightCount", (int)lights.size());
        char name[64];
        for (int i = 0; i < (int)lights.size() && i < 8; i++)
        {
            std::snprintf(name, sizeof(name), "uLightPos[%d]", i);
            sceneShader.setVec3(name, lights[i]);
            std::snprintf(name, sizeof(name), "uLightColor[%d]", i);
            sceneShader.setVec3(name, lightColor);
            std::snprintf(name, sizeof(name), "uLightIntensity[%d]", i);
            sceneShader.setFloat(name, intensities[i]);
        }

        // 纹理绑定
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texWall);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, texFloor);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, texCeil);
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, texLamp);
        sceneShader.setInt("uWallTex", 0);
        sceneShader.setInt("uFloorTex", 1);
        sceneShader.setInt("uCeilTex", 2);
        sceneShader.setInt("uLampTex", 3);

        gScene.draw(sceneShader);
        gScene.drawSilhouette(sceneShader, gCamera.Position);

        // ---------- HUD：右上角小地图 ----------
        std::vector<HudVert> hud;
        buildMinimap(hud);

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);

        hudShader.use();
        hudShader.setVec2("uScreen", glm::vec2((float)gWidth, (float)gHeight));

        glBindVertexArray(hudVAO);
        glBindBuffer(GL_ARRAY_BUFFER, hudVBO);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(hud.size() * sizeof(HudVert)), hud.data(), GL_DYNAMIC_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, (GLint)hud.size());
        glBindVertexArray(0);

        glEnable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);

        // ---------- 标题：FPS + 相机坐标（0.25 秒刷新一次）----------
        frameCount++;
        titleTimer += dt;
        if (titleTimer >= 0.25)
        {
            titleFps = frameCount / (float)titleTimer;
            std::string title = "后室 Backrooms  |  FPS: " + std::to_string((int)(titleFps + 0.5f)) +
                                "  |  相机: (" + std::to_string((int)gCamera.Position.x) + ", " +
                                std::to_string((int)gCamera.Position.y) + ", " +
                                std::to_string((int)gCamera.Position.z) + ")" +
                                "  |  种子: " + std::to_string(gScene.mSeed);
            glfwSetWindowTitle(window, title.c_str());
            titleTimer = 0.0;
            frameCount = 0;
        }

        glfwSwapBuffers(window);
    }

    glfwTerminate();
    return 0;
}
