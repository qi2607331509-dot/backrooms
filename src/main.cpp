// ============================================================================
//  main.cpp -- 第一视角低恐后室（OpenGL 3.3 核心模式）
//  运行：backrooms.exe [--seed N] [--shader shaders] [--capture 输出目录]
//  操作：WASD 移动 / 鼠标看 / Shift 快走 / F12 截图 / M 释放鼠标 / ESC 退出
// ============================================================================
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

#include "Camera.h"
#include "Capture.h"
#include "Level.h"
#include "Renderer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>

namespace
{
    Camera gCamera(glm::vec3(0.0f, 0.0f, 0.0f));
    GLFWwindow* gWindow = nullptr;
    float gLastX = 800.0f;
    float gLastY = 450.0f;
    bool gFirstMouse = true;
    bool gMouseCaptured = true;
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    (void)window;
    glViewport(0, 0, width, height);
}

void mouse_callback(GLFWwindow* window, double xpos, double ypos)
{
    (void)window;
    if (!gMouseCaptured)
        return;
    if (gFirstMouse)
    {
        gLastX = static_cast<float>(xpos);
        gLastY = static_cast<float>(ypos);
        gFirstMouse = false;
    }
    float xoffset = static_cast<float>(xpos) - gLastX;
    float yoffset = gLastY - static_cast<float>(ypos);
    gLastX = static_cast<float>(xpos);
    gLastY = static_cast<float>(ypos);
    gCamera.ProcessMouseMovement(xoffset, yoffset);
}

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset)
{
    (void)window;
    (void)xoffset;
    gCamera.ProcessMouseScroll(static_cast<float>(yoffset));
}

// 逐轴推进，避免穿墙；半径 0.32m 保证不穿模
void moveCamera(Camera& cam, const Level& level, const glm::vec3& delta)
{
    glm::vec3 p = cam.Position;
    glm::vec3 tryX = p + glm::vec3(delta.x, 0.0f, 0.0f);
    if (!level.collides(tryX, 0.32f))
        p.x = tryX.x;
    glm::vec3 tryZ = p + glm::vec3(0.0f, 0.0f, delta.z);
    if (!level.collides(tryZ, 0.32f))
        p.z = tryZ.z;
    cam.Position = p;
}

void processInput(GLFWwindow* window, Camera& cam, const Level& level, float dt, float& bobPhase,
                  bool& moving)
{
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    glm::vec3 front = glm::normalize(glm::vec3(cam.Front.x, 0.0f, cam.Front.z));
    glm::vec3 right = glm::normalize(glm::cross(front, glm::vec3(0.0f, 1.0f, 0.0f)));
    glm::vec3 move(0.0f);

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) move += front;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) move -= front;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) move += right;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) move -= right;

    moving = glm::length(move) > 0.001f;
    float speed = 3.1f;
    if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) speed *= 1.85f;

    if (moving)
    {
        glm::vec3 delta = glm::normalize(move) * speed * dt;
        moveCamera(cam, level, delta);
        bobPhase += dt * speed * 2.2f;
    }

    // 头部起伏：走路时轻微的上下 + 左右晃动
    float bob = moving ? (std::sin(bobPhase) * 0.035f) : 0.0f;
    float floorY = level.heightAt(cam.Position.x, cam.Position.z);
    cam.Position.y = floorY + 1.64f + bob;
}

// 人影：靠近就消失，走远后会出现在别处
void updateFigure(Level& level, const Camera& cam, float dt, glm::vec3& figurePos,
                  float& figureYaw, float& alpha)
{
    float d = glm::length(figurePos - cam.Position);
    float target = (d < 10.0f) ? 0.0f : 1.0f;
    alpha += (target - alpha) * std::min(1.0f, dt * 0.9f);
    if (alpha > 0.995f)
        alpha = 1.0f;
    if (alpha < 0.02f && d > 22.0f)
    {
        static std::mt19937 rng(1234u);
        std::uniform_int_distribution<int> ri(1, level.W - 2);
        std::uniform_int_distribution<int> rj(1, level.H - 2);
        for (int attempt = 0; attempt < 400; ++attempt)
        {
            int i = ri(rng), j = rj(rng);
            if (!level.isOpen(i, j))
                continue;
            glm::vec2 c = level.cellCenter(i, j);
            if (glm::length(glm::vec3(c.x, 0, c.y) - cam.Position) < 18.0f)
                continue;
            int len = 0;
            for (int dj = -1; dj <= 1; ++dj)
                len = std::max(len, level.isOpen(i, j + dj) ? 1 : 0);
            (void)len;
            figurePos = glm::vec3(c.x, level.heightAt(c.x, c.y), c.y);
            figureYaw = std::atan2(cam.Position.z - c.y, cam.Position.x - c.x);
            alpha = 1.0f;
            break;
        }
    }
}

int main(int argc, char** argv)
{
    uint32_t seed = 0;
    std::string shaderDir = "shaders";
    std::string captureDir;
    int width = 1600, height = 900;

    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp(argv[i], "--seed") == 0 && i + 1 < argc)
            seed = static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
        else if (std::strcmp(argv[i], "--shader") == 0 && i + 1 < argc)
            shaderDir = argv[++i];
        else if (std::strcmp(argv[i], "--capture") == 0 && i + 1 < argc)
            captureDir = argv[++i];
        else if (std::strcmp(argv[i], "--width") == 0 && i + 1 < argc)
            width = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--height") == 0 && i + 1 < argc)
            height = std::atoi(argv[++i]);
    }
    if (seed == 0)
        seed = static_cast<uint32_t>(std::random_device{}());

    if (!glfwInit())
    {
        std::printf("glfwInit 失败\n");
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);

    if (!captureDir.empty())
    {
        int n = runCaptureMode(captureDir, seed, width, height, shaderDir);
        std::printf("[capture] 完成 %d 张，seed=%u\n", n, seed);
        glfwTerminate();
        return n > 0 ? 0 : -1;
    }

    gWindow = glfwCreateWindow(width, height, "Backrooms", nullptr, nullptr);
    if (!gWindow)
    {
        std::printf("创建窗口失败\n");
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(gWindow);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::printf("GLAD 初始化失败\n");
        return -1;
    }
    glfwSetFramebufferSizeCallback(gWindow, framebuffer_size_callback);
    glfwSetCursorPosCallback(gWindow, mouse_callback);
    glfwSetScrollCallback(gWindow, scroll_callback);
    glfwSetInputMode(gWindow, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glEnable(GL_MULTISAMPLE);

    std::printf("OpenGL: %s\n", glGetString(GL_VERSION));
    std::printf("操作：WASD 移动 | 鼠标看 | Shift 快走 | F12 截图 | M 释放鼠标 | ESC 退出\n");

    Level level;
    level.generate(seed);
    {
        Stats st = level.stats();
        std::printf("关卡 seed=%u | 开放格 %d | 直线走廊 %d 段 | 岔路 %d | 转角 %d | 死胡同 %d\n",
                    seed, st.openCells, st.corridorRuns, st.branches, st.corners, st.deadEnds);
        std::printf("          坡道格 %d | 点光源 %d | 顶点 %d\n", st.rampCells, st.lights,
                    st.vertices);
    }

    Renderer renderer;
    if (!renderer.init(shaderDir))
    {
        std::printf("着色器初始化失败，检查 %s 目录\n", shaderDir.c_str());
        return -1;
    }
    renderer.uploadLevel(level);

    float startYaw = level.anchors.empty() ? 0.0f : level.anchors.front().pose.yaw;
    gCamera = Camera(glm::vec3(level.spawnPos.x, level.heightAt(level.spawnPos.x, level.spawnPos.z) + 1.64f,
                               level.spawnPos.z),
                     glm::vec3(0.0f, 1.0f, 0.0f), startYaw, 0.0f);

    glm::vec3 figurePos = level.figurePos;
    float figureYaw = level.figureYaw;
    float figureAlpha = 1.0f;
    float bobPhase = 0.0f;
    bool moving = false;

    double last = glfwGetTime();
    double clock = 0.0;
    double titleTimer = 0.0;
    int frames = 0;
    int shotIndex = 0;

    while (!glfwWindowShouldClose(gWindow))
    {
        double now = glfwGetTime();
        float dt = static_cast<float>(std::min(0.05, now - last));
        last = now;
        clock += dt;

        // 鼠标开关
        static bool mPressed = false;
        bool mDown = glfwGetKey(gWindow, GLFW_KEY_M) == GLFW_PRESS;
        if (mDown && !mPressed)
        {
            gMouseCaptured = !gMouseCaptured;
            glfwSetInputMode(gWindow, GLFW_CURSOR,
                             gMouseCaptured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
            gFirstMouse = true;
        }
        mPressed = mDown;

        // 手动截图
        static bool f12Pressed = false;
        bool f12Down = glfwGetKey(gWindow, GLFW_KEY_F12) == GLFW_PRESS;
        if (f12Down && !f12Pressed)
        {
            int w = 0, h = 0;
            glfwGetFramebufferSize(gWindow, &w, &h);
            char path[64];
            std::snprintf(path, sizeof(path), "shot_%02d.bmp", shotIndex++);
            if (saveScreenshotBMP(path, w, h))
                std::printf("已保存截图 %s\n", path);
        }
        f12Pressed = f12Down;

        processInput(gWindow, gCamera, level, dt, bobPhase, moving);
        updateFigure(level, gCamera, dt, figurePos, figureYaw, figureAlpha);

        int fbw = 0, fbh = 0;
        glfwGetFramebufferSize(gWindow, &fbw, &fbh);
        renderer.render(gCamera, fbw, fbh, static_cast<float>(clock), figurePos, figureYaw,
                        figureAlpha);

        glfwSwapBuffers(gWindow);
        glfwPollEvents();

        // 标题栏：FPS + 相机坐标，周期刷新
        ++frames;
        titleTimer += dt;
        if (titleTimer >= 0.25)
        {
            double fps = frames / titleTimer;
            char title[192];
            std::snprintf(title, sizeof(title), "Backrooms | FPS %5.1f | pos (%.2f, %.2f, %.2f)",
                          fps, gCamera.Position.x, gCamera.Position.y, gCamera.Position.z);
            glfwSetWindowTitle(gWindow, title);
            frames = 0;
            titleTimer = 0.0;
        }
    }

    renderer.shutdown();
    glfwTerminate();
    return 0;
}