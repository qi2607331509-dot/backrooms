#pragma once
// ============================================================================
//  Minimap.h -- 窗口右上角的俯视小地图（完全由 CPU 生成 NDC 顶点）
// ============================================================================
#include "Level.h"

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <vector>

class Minimap
{
public:
    void init(const char* vertPath, const char* fragPath);
    void build(const Level& level, const glm::vec3& player, float yaw,
               const glm::vec3& figure, float figureAlpha);
    void draw(int winW, int winH);
    void shutdown();

private:
    GLuint vao_ = 0, vbo_ = 0;
    GLuint program_ = 0;
    std::vector<float> data_;   // x, y, r, g, b

    void pushTri(glm::vec2 a, glm::vec2 b, glm::vec2 c, glm::vec3 col);
    void pushRect(glm::vec2 mn, glm::vec2 mx, glm::vec3 col);
    void pushCircle(glm::vec2 c, float r, glm::vec3 col, int seg);
};