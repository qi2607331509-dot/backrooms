#pragma once
// ============================================================================
//  Renderer.h -- 场景渲染器：几何上传、8 个最近点光源、雾、人影、小地图
// ============================================================================
#include "Camera.h"
#include "Level.h"
#include "Minimap.h"

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <string>

class Renderer
{
public:
    bool init(const std::string& shaderDir);
    void uploadLevel(const Level& level);
    void render(Camera& camera, int width, int height, float time,
                const glm::vec3& figurePos, float figureYaw, float figureAlpha);
    void shutdown();

    // 与 shader 中完全一致的灯管亮度模型（点光源与发光面同步）
    static float lampLevel(float seed, float time, int zone);

private:
    const Level* levelPtr_ = nullptr;   // 由 uploadLevel 记录，供小地图与光源使用

    GLuint sceneProgram_ = 0;
    GLuint staticVao_ = 0, staticVbo_ = 0;
    GLuint figureVao_ = 0, figureVbo_ = 0;
    GLsizei staticCount_ = 0, figureCount_ = 0;
    Minimap minimap_;

    // uniform 位置缓存
    GLint uViewProj_ = -1, uModel_ = -1, uCamPos_ = -1, uTime_ = -1;
    GLint uFogColor_ = -1, uFogDensity_ = -1, uAmbient_ = -1, uNumLights_ = -1;
    GLint uLightPos_ = -1, uLightColor_ = -1, uLightLevel_ = -1;
    GLint uFigureAlpha_ = -1, uRes_ = -1;

    void setupMesh(GLuint vao, GLuint vbo, const std::vector<Vertex>& verts, GLsizei& count);
};