#pragma once
// ============================================================================
//  Level.h -- 程序化后室关卡：随机迷宫 + 坡道 + 分区 + 灯具 + 几何生成
//  所有几何、光照数据都由代码生成，运行时不读取任何外部模型/贴图/音频。
// ============================================================================
#include <glm/glm.hpp>
#include <cstdint>
#include <string>
#include <vector>

// 顶点布局：位置 / 法线 / UV / 材质 / 种子 / 分区
struct Vertex
{
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec2 uv;
    float mat;    // 0 地毯  1 墙纸  2 天花板  3 荧光灯管  4 安全出口牌  5 人影  6 门
    float seed;   // 用于灯管闪烁、污渍分布等程序化随机
    float zone;   // 0 常规黄区  1 红色维护区  2 失明区
};

struct Light
{
    glm::vec3 pos;        // 世界坐标
    glm::vec3 color;      // 灯具色温（分区决定）
    float intensity;      // 基础亮度
    float seed;           // 闪烁种子
    float badness;        // 闪烁倾向 0..1
    float dim;            // 常态调光 0..1
    int zone;
};

// 关卡统计（写进说明文档）
struct Stats
{
    int openCells = 0;
    int branches = 0;      // 岔路口（>=3 个开口的格子）
    int corners = 0;       // 转角
    int deadEnds = 0;      // 死胡同
    int corridorRuns = 0;  // 长度 >=3 格的直线走廊段
    int rampCells = 0;     // 坡道格
    int lights = 0;
    int vertices = 0;
};

// 相机位姿（截图锚点用）
struct Pose
{
    glm::vec3 eye;
    float yaw;
    float pitch;
};

struct Anchor
{
    std::string name;   // 截图文件名
    std::string note;   // 说明文字
    Pose pose;
};

class Level
{
public:
    // 世界规模（米）
    float cellSize = 4.0f;
    int W = 41;             // 网格列数（奇数，迷宫生成用）
    int H = 41;             // 网格行数
    static constexpr float kCeilH = 3.0f;   // 层高

    std::vector<unsigned char> open;   // 每格是否可走
    std::vector<unsigned char> zone;   // 每格分区
    std::vector<float> hCell;          // 每格地面高度
    std::vector<float> hNode;          // 每个网格节点高度（(W+1)*(H+1)）
    std::vector<Light> lights;
    std::vector<Vertex> mesh;          // 静态场景
    std::vector<Vertex> figureMesh;    // 人影（独立模型矩阵）

    int exitCell_ = -1;   // 挂安全出口牌的死胡同
    int doorCell_ = -1;   // 挂门的死胡同

    glm::vec3 spawnPos;
    glm::vec3 figurePos;
    float figureYaw = 0.0f;

    std::vector<Anchor> anchors;       // 自动截图用的相机位姿

    void generate(uint32_t seed);
    void buildGeometry();
    Stats stats() const;

    // ---- 查询 ----
    bool inBounds(int i, int j) const { return i >= 0 && j >= 0 && i < W && j < H; }
    bool isOpen(int i, int j) const { return inBounds(i, j) && open[i * H + j] != 0; }
    unsigned char zoneAt(int i, int j) const { return zone[i * H + j]; }
    float cellHeightAt(int i, int j) const { return isOpen(i, j) ? hCell[i * H + j] : 0.0f; }

    // 地面高度（节点双线性插值，和网格面片完全一致）
    float heightAt(float x, float z) const;
    // 该点是否撞到墙体
    bool collides(const glm::vec3& p, float radius) const;

    glm::vec2 cellCenter(int i, int j) const
    {
        return glm::vec2((i + 0.5f) * cellSize, (j + 0.5f) * cellSize);
    }

private:
    void carveMaze(uint32_t seed);
    void carveRooms(std::vector<int>& rooms);
    void carveSlopes(std::vector<int>& slopeRuns);
    void computeNodeHeights();
    void assignZones(int& redSeedCell, int& darkSeedCell, int& exitCell, int& doorCell);
    void placeLights();
    void emplaceQuad(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c,
                     const glm::vec3& d, const glm::vec3& wantNormal, float mat,
                     float seed, float zoneId, glm::vec2 uvA = glm::vec2(0, 0),
                     glm::vec2 uvB = glm::vec2(1, 0), glm::vec2 uvC = glm::vec2(1, 1),
                     glm::vec2 uvD = glm::vec2(0, 1));
    void buildFigure();
    void buildAnchors(int exitCell, int doorCell, int redSeedCell, int darkSeedCell,
                      const std::vector<int>& slopeRuns);
    int straightRunLength(int i, int j, int di, int dj) const;
};