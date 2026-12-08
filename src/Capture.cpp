#include "Capture.h"

#include "Camera.h"
#include "Level.h"
#include "Renderer.h"

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>

namespace
{
#pragma pack(push, 1)
    struct BMPFileHeader
    {
        uint16_t bfType;
        uint32_t bfSize;
        uint16_t bfReserved1;
        uint16_t bfReserved2;
        uint32_t bfOffBits;
    };
    struct BMPInfoHeader
    {
        uint32_t biSize;
        int32_t biWidth;
        int32_t biHeight;
        uint16_t biPlanes;
        uint16_t biBitCount;
        uint32_t biCompression;
        uint32_t biSizeImage;
        int32_t biXPelsPerMeter;
        int32_t biYPelsPerMeter;
        uint32_t biClrUsed;
        uint32_t biClrImportant;
    };
#pragma pack(pop)
} // namespace

bool saveScreenshotBMP(const std::string& path, int width, int height)
{
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    const int rowBytes = width * 3;
    const int rowPadded = (rowBytes + 3) & ~3;
    const uint32_t imageSize = static_cast<uint32_t>(rowPadded) * height;

    BMPFileHeader fh{};
    fh.bfType = 0x4D42;
    fh.bfOffBits = sizeof(BMPFileHeader) + sizeof(BMPInfoHeader);
    fh.bfSize = fh.bfOffBits + imageSize;

    BMPInfoHeader ih{};
    ih.biSize = sizeof(BMPInfoHeader);
    ih.biWidth = width;
    ih.biHeight = height;   // 正数：自下而上，与 glReadPixels 一致
    ih.biPlanes = 1;
    ih.biBitCount = 24;
    ih.biCompression = 0;
    ih.biSizeImage = imageSize;
    ih.biXPelsPerMeter = 2835;
    ih.biYPelsPerMeter = 2835;

    std::ofstream out(path, std::ios::binary);
    if (!out)
        return false;
    out.write(reinterpret_cast<const char*>(&fh), sizeof(fh));
    out.write(reinterpret_cast<const char*>(&ih), sizeof(ih));

    std::vector<unsigned char> row(static_cast<size_t>(rowPadded), 0);
    for (int y = 0; y < height; ++y)
    {
        const unsigned char* src = pixels.data() + static_cast<size_t>(y) * rowBytes;
        for (int x = 0; x < width; ++x)
        {
            row[x * 3 + 0] = src[x * 3 + 2];   // B
            row[x * 3 + 1] = src[x * 3 + 1];   // G
            row[x * 3 + 2] = src[x * 3 + 0];   // R
        }
        out.write(reinterpret_cast<const char*>(row.data()), rowPadded);
    }
    return true;
}

int runCaptureMode(const std::string& outDir, uint32_t seed, int width, int height,
                   const std::string& shaderDir)
{
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_SAMPLES, 4);
    GLFWwindow* window = glfwCreateWindow(width, height, "Backrooms capture", nullptr, nullptr);
    if (!window)
    {
        std::printf("[capture] 无法创建窗口\n");
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::printf("[capture] GLAD 初始化失败\n");
        return -1;
    }
    glEnable(GL_MULTISAMPLE);

    Level level;
    level.generate(seed);
    {
        Stats st = level.stats();
        std::printf("[capture] seed=%u 开放格=%d 走廊段=%d 岔路=%d 转角=%d 死胡同=%d 坡道格=%d "
                    "光源=%d 顶点=%d 锚点=%d\n",
                    seed, st.openCells, st.corridorRuns, st.branches, st.corners, st.deadEnds,
                    st.rampCells, st.lights, st.vertices, static_cast<int>(level.anchors.size()));
    }

    Renderer renderer;
    renderer.init(shaderDir);
    renderer.uploadLevel(level);

    // ---- 调试：导出 ASCII 地图 ----
    {
        std::vector<std::string> rows(level.H, std::string(level.W, '#'));
        for (int i = 0; i < level.W; ++i)
            for (int j = 0; j < level.H; ++j)
                if (level.isOpen(i, j))
                    rows[j][i] = (level.zoneAt(i, j) == 1) ? 'r'
                                 : (level.zoneAt(i, j) == 2) ? 'b' : '.';
        for (size_t k = 0; k < level.anchors.size(); ++k)
        {
            int i = static_cast<int>(level.anchors[k].pose.eye.x / level.cellSize);
            int j = static_cast<int>(level.anchors[k].pose.eye.z / level.cellSize);
            if (i >= 0 && j >= 0 && i < level.W && j < level.H)
                rows[j][i] = static_cast<char>('0' + (k % 10));
        }
        std::ofstream mf(outDir + "/map.txt");
        for (int j = 0; j < level.H; ++j)
            mf << rows[j] << "\n";
        for (size_t k = 0; k < level.anchors.size(); ++k)
        {
            int i = static_cast<int>(level.anchors[k].pose.eye.x / level.cellSize);
            int j = static_cast<int>(level.anchors[k].pose.eye.z / level.cellSize);
            mf << k << " " << level.anchors[k].name << " cell(" << i << "," << j
               << ") yaw=" << level.anchors[k].pose.yaw << "\n";
        }
    }

    int ok = 0;
    for (size_t i = 0; i < level.anchors.size(); ++i)
    {
        const Anchor& a = level.anchors[i];
        Camera cam(a.pose.eye, glm::vec3(0, 1, 0), a.pose.yaw, a.pose.pitch);
        float t = 7.0f + static_cast<float>(i) * 1.37f;

        // 多画一帧，确保灯管闪烁状态稳定、多重采样解析完成
        renderer.render(cam, width, height, t, level.figurePos, level.figureYaw, 1.0f);
        renderer.render(cam, width, height, t, level.figurePos, level.figureYaw, 1.0f);
        glFinish();

        std::string path = outDir + "/" + a.name + ".bmp";
        if (saveScreenshotBMP(path, width, height))
        {
            std::printf("[capture] %s  ->  %s\n", a.name.c_str(), path.c_str());
            ++ok;
        }
        else
        {
            std::printf("[capture] %s 写入失败\n", a.name.c_str());
        }
    }

    renderer.shutdown();
    glfwDestroyWindow(window);
    return ok;
}