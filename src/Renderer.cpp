#include "Renderer.h"

#include "Shader.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace
{
    inline float h11(float p)
    {
        p = p * 0.1031f;
        p = p - std::floor(p);
        p = p * (p + 33.33f);
        p = p * (p + p);
        return p - std::floor(p);
    }

    inline float smoothstepf(float e0, float e1, float x)
    {
        float t = (x - e0) / (e1 - e0);
        t = std::min(1.0f, std::max(0.0f, t));
        return t * t * (3.0f - 2.0f * t);
    }

    inline float badnessOf(float s, int zone)
    {
        float b = 0.22f + 0.55f * h11(s * 1.7f);
        if (zone == 2) b = 0.85f;
        else if (zone == 1) b = 0.55f + 0.35f * h11(s * 1.7f);
        return b;
    }

    inline float dimOf(float s, int zone)
    {
        float d = 0.80f + 0.20f * h11(s * 2.9f);
        if (zone == 2) d *= 0.18f;
        else if (zone == 1) d *= 0.70f;
        return d;
    }
} // namespace

float Renderer::lampLevel(float seed, float t, int zone)
{
    float badness = badnessOf(seed, zone);
    float dim = dimOf(seed, zone);
    float tt = t * 2.0f + seed * 7.0f;
    float s = std::floor(tt);
    float f = smoothstepf(0.35f, 1.0f, tt - s);
    float a = h11(s * 1.31f + seed * 0.77f);
    float b = h11((s + 1.0f) * 1.31f + seed * 0.77f);
    float n = a + (b - a) * f;
    float thr = 0.06f + (0.62f - 0.06f) * badness;
    float deep = 0.55f + (0.03f - 0.55f) * badness;
    float k = smoothstepf(thr * 0.75f, thr, n);
    float shimmer = 1.0f - 0.05f * (0.5f + 0.5f * std::sin(t * 47.0f + seed * 31.0f));
    return dim * (deep + (1.0f - deep) * k) * shimmer;
}

bool Renderer::init(const std::string& shaderDir)
{
    Shader shader((shaderDir + "/scene.vert").c_str(), (shaderDir + "/scene.frag").c_str());
    sceneProgram_ = shader.ID;

    uViewProj_ = glGetUniformLocation(sceneProgram_, "uViewProj");
    uModel_ = glGetUniformLocation(sceneProgram_, "uModel");
    uCamPos_ = glGetUniformLocation(sceneProgram_, "uCamPos");
    uTime_ = glGetUniformLocation(sceneProgram_, "uTime");
    uFogColor_ = glGetUniformLocation(sceneProgram_, "uFogColor");
    uFogDensity_ = glGetUniformLocation(sceneProgram_, "uFogDensity");
    uAmbient_ = glGetUniformLocation(sceneProgram_, "uAmbient");
    uNumLights_ = glGetUniformLocation(sceneProgram_, "uNumLights");
    uLightPos_ = glGetUniformLocation(sceneProgram_, "uLightPos[0]");
    uLightColor_ = glGetUniformLocation(sceneProgram_, "uLightColor[0]");
    uLightLevel_ = glGetUniformLocation(sceneProgram_, "uLightLevel[0]");
    uFigureAlpha_ = glGetUniformLocation(sceneProgram_, "uFigureAlpha");
    uRes_ = glGetUniformLocation(sceneProgram_, "uRes");

    minimap_.init((shaderDir + "/minimap.vert").c_str(), (shaderDir + "/minimap.frag").c_str());

    glGenVertexArrays(1, &staticVao_);
    glGenBuffers(1, &staticVbo_);
    glGenVertexArrays(1, &figureVao_);
    glGenBuffers(1, &figureVbo_);
    return sceneProgram_ != 0;
}

void Renderer::setupMesh(GLuint vao, GLuint vbo, const std::vector<Vertex>& verts, GLsizei& count)
{
    std::vector<float> buf;
    buf.reserve(verts.size() * 12);
    for (const Vertex& v : verts)
    {
        buf.push_back(v.pos.x); buf.push_back(v.pos.y); buf.push_back(v.pos.z);
        buf.push_back(v.normal.x); buf.push_back(v.normal.y); buf.push_back(v.normal.z);
        buf.push_back(v.uv.x); buf.push_back(v.uv.y);
        buf.push_back(v.mat);
        buf.push_back(v.seed);
        buf.push_back(v.zone);
        buf.push_back(0.0f);   // 对齐到 12 个 float
    }
    count = static_cast<GLsizei>(verts.size());

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(buf.size() * sizeof(float)),
                 buf.data(), GL_STATIC_DRAW);
    const GLsizei stride = 12 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, stride, (void*)(8 * sizeof(float)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, stride, (void*)(9 * sizeof(float)));
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(5, 1, GL_FLOAT, GL_FALSE, stride, (void*)(10 * sizeof(float)));
    glEnableVertexAttribArray(5);
    glBindVertexArray(0);
}

void Renderer::uploadLevel(const Level& level)
{
    levelPtr_ = &level;
    setupMesh(staticVao_, staticVbo_, level.mesh, staticCount_);
    setupMesh(figureVao_, figureVbo_, level.figureMesh, figureCount_);
}

void Renderer::render(Camera& camera, int width, int height, float time,
                      const glm::vec3& figurePos, float figureYaw, float figureAlpha)
{
    glViewport(0, 0, width, height);
    glClearColor(0.02f, 0.018f, 0.012f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);

    float aspect = static_cast<float>(width) / static_cast<float>(std::max(1, height));
    glm::mat4 proj = glm::perspective(glm::radians(camera.Zoom), aspect, 0.05f, 220.0f);
    glm::mat4 view = camera.GetViewMatrix();
    glm::mat4 viewProj = proj * view;

    // ---- 选最近的 8 个光源 ----
    const auto& lights = levelPtr_->lights;
    std::vector<int> order(lights.size());
    for (size_t i = 0; i < lights.size(); ++i) order[i] = static_cast<int>(i);
    if (order.size() > 8)
    {
        std::partial_sort(order.begin(), order.begin() + 8, order.end(), [&](int a, int b) {
            glm::vec3 da = lights[a].pos - camera.Position;
            glm::vec3 db = lights[b].pos - camera.Position;
            return glm::dot(da, da) < glm::dot(db, db);
        });
        order.resize(8);
    }
    glm::vec3 lpos[8], lcol[8];
    float llev[8];
    for (size_t i = 0; i < order.size(); ++i)
    {
        const Light& L = lights[order[i]];
        lpos[i] = L.pos;
        lcol[i] = L.color;
        llev[i] = L.intensity * lampLevel(L.seed, time, L.zone);
    }

    glUseProgram(sceneProgram_);
    glUniformMatrix4fv(uViewProj_, 1, GL_FALSE, glm::value_ptr(viewProj));
    glUniform3fv(uCamPos_, 1, glm::value_ptr(camera.Position));
    glUniform1f(uTime_, time);
    glUniform3f(uFogColor_, 0.175f, 0.148f, 0.096f);
    glUniform1f(uFogDensity_, 0.049f);
    glUniform3f(uAmbient_, 0.085f, 0.078f, 0.058f);
    glUniform1i(uNumLights_, static_cast<int>(order.size()));
    glUniform3fv(uLightPos_, static_cast<GLsizei>(order.size()), glm::value_ptr(lpos[0]));
    glUniform3fv(uLightColor_, static_cast<GLsizei>(order.size()), glm::value_ptr(lcol[0]));
    glUniform1fv(uLightLevel_, static_cast<GLsizei>(order.size()), llev);
    glUniform2f(uRes_, static_cast<float>(width), static_cast<float>(height));

    glm::mat4 identity(1.0f);
    glUniformMatrix4fv(uModel_, 1, GL_FALSE, glm::value_ptr(identity));
    glUniform1f(uFigureAlpha_, 1.0f);

    glBindVertexArray(staticVao_);
    glDrawArrays(GL_TRIANGLES, 0, staticCount_);

    // ---- 人影（半透明剪影） ----
    if (figureAlpha > 0.01f && figureCount_ > 0)
    {
        glm::mat4 model(1.0f);
        model = glm::translate(model, figurePos);
        model = glm::rotate(model, figureYaw, glm::vec3(0, 1, 0));
        glUniformMatrix4fv(uModel_, 1, GL_FALSE, glm::value_ptr(model));
        glUniform1f(uFigureAlpha_, figureAlpha);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glBindVertexArray(figureVao_);
        glDrawArrays(GL_TRIANGLES, 0, figureCount_);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glUniform1f(uFigureAlpha_, 1.0f);
        glUniformMatrix4fv(uModel_, 1, GL_FALSE, glm::value_ptr(identity));
    }

    glBindVertexArray(0);

    // ---- 小地图 ----
    minimap_.build(*levelPtr_, camera.Position, camera.Yaw, figurePos, figureAlpha);
    minimap_.draw(width, height);
    glViewport(0, 0, width, height);
}

void Renderer::shutdown()
{
    minimap_.shutdown();
    if (staticVbo_) glDeleteBuffers(1, &staticVbo_);
    if (staticVao_) glDeleteVertexArrays(1, &staticVao_);
    if (figureVbo_) glDeleteBuffers(1, &figureVbo_);
    if (figureVao_) glDeleteVertexArrays(1, &figureVao_);
    if (sceneProgram_) glDeleteProgram(sceneProgram_);
}