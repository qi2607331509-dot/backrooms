#include "Minimap.h"

#include "Shader.h"

#include <algorithm>
#include <cstdio>
#include <cmath>

namespace
{
    const float kSize = 250.0f;    // 小地图边长（像素）
    const float kInset = 16.0f;    // 与窗口边缘的间距
    const int kSegments = 14;
}

void Minimap::init(const char* vertPath, const char* fragPath)
{
    Shader shader(vertPath, fragPath);
    program_ = shader.ID;

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float),
                          (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

void Minimap::shutdown()
{
    if (vbo_) glDeleteBuffers(1, &vbo_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    if (program_) glDeleteProgram(program_);
    vbo_ = vao_ = program_ = 0;
}

void Minimap::pushTri(glm::vec2 a, glm::vec2 b, glm::vec2 c, glm::vec3 col)
{
    data_.push_back(a.x); data_.push_back(a.y); data_.push_back(col.r); data_.push_back(col.g); data_.push_back(col.b);
    data_.push_back(b.x); data_.push_back(b.y); data_.push_back(col.r); data_.push_back(col.g); data_.push_back(col.b);
    data_.push_back(c.x); data_.push_back(c.y); data_.push_back(col.r); data_.push_back(col.g); data_.push_back(col.b);
}

void Minimap::pushRect(glm::vec2 mn, glm::vec2 mx, glm::vec3 col)
{
    glm::vec2 a(mn.x, mn.y), b(mx.x, mn.y), c(mx.x, mx.y), d(mn.x, mx.y);
    pushTri(a, b, c, col);
    pushTri(a, c, d, col);
}

void Minimap::pushCircle(glm::vec2 c, float r, glm::vec3 col, int seg)
{
    for (int k = 0; k < seg; ++k)
    {
        float a0 = 6.2831853f * k / seg;
        float a1 = 6.2831853f * (k + 1) / seg;
        pushTri(c, c + glm::vec2(std::cos(a0), std::sin(a0)) * r,
                c + glm::vec2(std::cos(a1), std::sin(a1)) * r, col);
    }
}

void Minimap::build(const Level& level, const glm::vec3& player, float yaw,
                    const glm::vec3& figure, float figureAlpha)
{
    data_.clear();
    const float S = kSize;

    auto toNDC = [&](glm::vec2 p) { return glm::vec2(p.x / S * 2.0f - 1.0f, p.y / S * 2.0f - 1.0f); };

    auto addTri = [&](glm::vec2 a, glm::vec2 b, glm::vec2 c, glm::vec3 col) {
        pushTri(toNDC(a), toNDC(b), toNDC(c), col);
    };
    auto addRect = [&](glm::vec2 mn, glm::vec2 mx, glm::vec3 col) {
        glm::vec2 a(mn.x, mn.y), b(mx.x, mn.y), c(mx.x, mx.y), d(mn.x, mx.y);
        addTri(a, b, c, col);
        addTri(a, c, d, col);
    };
    auto addCircle = [&](glm::vec2 c, float r, glm::vec3 col, int seg) {
        for (int k = 0; k < seg; ++k)
        {
            float a0 = 6.2831853f * k / seg;
            float a1 = 6.2831853f * (k + 1) / seg;
            addTri(c, c + glm::vec2(std::cos(a0), std::sin(a0)) * r,
                   c + glm::vec2(std::cos(a1), std::sin(a1)) * r, col);
        }
    };

    // 背板
    addRect(glm::vec2(0.0f), glm::vec2(S, S), glm::vec3(0.022f, 0.024f, 0.028f));

    float cs = (S - 22.0f) / static_cast<float>(std::max(level.W, level.H));
    float ox = (S - level.W * cs) * 0.5f;
    float oy = (S - level.H * cs) * 0.5f;

    for (int i = 0; i < level.W; ++i)
        for (int j = 0; j < level.H; ++j)
        {
            if (!level.isOpen(i, j))
                continue;
            glm::vec3 col;
            unsigned char z = level.zoneAt(i, j);
            if (z == 1) col = glm::vec3(0.58f, 0.17f, 0.12f);
            else if (z == 2) col = glm::vec3(0.17f, 0.26f, 0.33f);
            else col = glm::vec3(0.52f, 0.46f, 0.22f);
            addRect(glm::vec2(ox + i * cs, oy + j * cs),
                    glm::vec2(ox + (i + 1) * cs - 0.7f, oy + (j + 1) * cs - 0.7f), col);
        }

    // 出口牌位置用绿点标记
    if (level.exitCell_ >= 0)
    {
        int i = level.exitCell_ / level.H, j = level.exitCell_ % level.H;
        addCircle(glm::vec2(ox + (i + 0.5f) * cs, oy + (j + 0.5f) * cs), cs * 0.55f,
                  glm::vec3(0.35f, 1.0f, 0.5f), 10);
    }

    // 人影：只有还在场上的时候才显示
    if (figureAlpha > 0.15f)
    {
        glm::vec2 fp(ox + (figure.x / level.cellSize) * cs, oy + (figure.z / level.cellSize) * cs);
        addCircle(fp, cs * 0.5f, glm::vec3(0.75f, 0.08f, 0.08f), 10);
    }

    // 玩家：三角形指向朝向
    {
        glm::vec2 pp(ox + (player.x / level.cellSize) * cs, oy + (player.z / level.cellSize) * cs);
        float yawRad = yaw * 3.14159265358979f / 180.0f;
        glm::vec2 dir(std::cos(yawRad), std::sin(yawRad));
        glm::vec2 side(-dir.y, dir.x);
        float r = std::max(3.0f, cs * 0.9f);
        addTri(pp + dir * r, pp - dir * r * 0.55f + side * r * 0.62f,
               pp - dir * r * 0.55f - side * r * 0.62f, glm::vec3(0.95f, 0.95f, 0.95f));
    }

    // 边框
    glm::vec3 bc(0.55f, 0.50f, 0.30f);
    addRect(glm::vec2(0, 0), glm::vec2(S, 2.0f), bc);
    addRect(glm::vec2(0, S - 2.0f), glm::vec2(S, S), bc);
    addRect(glm::vec2(0, 0), glm::vec2(2.0f, S), bc);
    addRect(glm::vec2(S - 2.0f, 0), glm::vec2(S, S), bc);

}

void Minimap::draw(int winW, int winH)
{
    if (data_.empty())
        return;

    {
        // 小地图在窗口右上角绘制，视口与裁剪框都用窗口像素坐标
    }

    glViewport(winW - static_cast<int>(kSize) - static_cast<int>(kInset),
               winH - static_cast<int>(kSize) - static_cast<int>(kInset),
               static_cast<int>(kSize), static_cast<int>(kSize));
    glEnable(GL_SCISSOR_TEST);
    glScissor(winW - static_cast<int>(kSize) - static_cast<int>(kInset),
              winH - static_cast<int>(kSize) - static_cast<int>(kInset),
              static_cast<int>(kSize), static_cast<int>(kSize));

    // 小地图是纯 2D 叠加层：关掉深度测试与深度写入，避免被场景深度遮挡
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glUseProgram(program_);
    glUniform1f(glGetUniformLocation(program_, "uAlpha"), 0.90f);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(data_.size() * sizeof(float)),
                 data_.data(), GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(data_.size() / 5));
    glBindVertexArray(0);

    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
}