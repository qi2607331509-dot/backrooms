// ============================================================================
//  Level.cpp -- 后室场景的程序化生成
//  布局：偶数网格递归回溯迷宫 + 房间 + 环路，附带上下坡走廊、红色维护区、
//  失明区、安全出口牌与一扇打不开的门。几何全部在此生成。
// ============================================================================
#include "Level.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <random>

namespace
{
    constexpr float kPi = 3.14159265358979323846f;
    const int kDirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

    inline float hashf(float p)
    {
        // 与 GLSL 中 hash11 完全一致的哈希
        p = p * 0.1031f;
        p = p - std::floor(p);
        p = p * (p + 33.33f);
        p = p * (p + p);
        return p - std::floor(p);
    }
} // namespace

void Level::generate(uint32_t seed)
{
    open.assign(static_cast<size_t>(W) * H, 0);
    zone.assign(static_cast<size_t>(W) * H, 0);
    hCell.assign(static_cast<size_t>(W) * H, 0.0f);
    hNode.assign(static_cast<size_t>(W + 1) * (H + 1), 0.0f);
    lights.clear();
    mesh.clear();
    anchors.clear();

    // ---- 1. 迷宫主体 ----
    carveMaze(seed);

    // ---- 2. 随机房间（打破纯迷宫的压抑感） ----
    std::vector<int> rooms;
    carveRooms(rooms);

    // ---- 3. 出生点 + 大厅 ----
    int ci = (W / 2) | 1;
    int cj = (H / 2) | 1;
    if (!isOpen(ci, cj))
    {
        // 找一个离中心最近的可走格
        float best = 1e9f;
        for (int i = 1; i < W - 1; ++i)
            for (int j = 1; j < H - 1; ++j)
                if (isOpen(i, j))
                {
                    float d = static_cast<float>((i - ci) * (i - ci) + (j - cj) * (j - cj));
                    if (d < best)
                    {
                        best = d;
                        ci = i;
                        cj = j;
                    }
                }
    }
    for (int di = -2; di <= 2; ++di)
        for (int dj = -2; dj <= 2; ++dj)
            if (inBounds(ci + di, cj + dj))
                open[(ci + di) * H + (cj + dj)] = 1;

    glm::vec2 sc = cellCenter(ci, cj);
    spawnPos = glm::vec3(sc.x, 0.0f, sc.y);

    // ---- 4. 上下坡 ----
    std::vector<int> slopeRuns;
    carveSlopes(slopeRuns);
    computeNodeHeights();

    // ---- 5. 分区、出口牌、门、灯 ----
    int redSeed = -1, darkSeed = -1, exitCell = -1, doorCell = -1;
    assignZones(redSeed, darkSeed, exitCell, doorCell);
    exitCell_ = exitCell;
    doorCell_ = doorCell;
    placeLights();

    // ---- 6. 几何 ----
    buildGeometry();
    buildFigure();

    // 人影：放在离出生点较远、且视野通透的格子上
    {
        float bestScore = -1.0f;
        int bestCell = -1, bestDir = 0;
        for (int i = 1; i < W - 1; ++i)
            for (int j = 1; j < H - 1; ++j)
            {
                int idx = i * H + j;
                if (!isOpen(i, j))
                    continue;
                float dist = glm::length(glm::vec2(i * cellSize, j * cellSize) - glm::vec2(sc.x, sc.y));
                if (dist < 18.0f)
                    continue;
                for (int d = 0; d < 4; ++d)
                {
                    int len = straightRunLength(i, j, kDirs[d][0], kDirs[d][1]);
                    if (len < 4)
                        continue;
                    float score = dist + len * 4.0f;
                    if (score > bestScore)
                    {
                        bestScore = score;
                        bestCell = idx;
                        bestDir = d;
                    }
                }
            }
        if (bestCell < 0)
        {
            bestCell = ci * H + cj;
            bestDir = 0;
        }
        int i = bestCell / H, j = bestCell % H;
        glm::vec2 c = cellCenter(i, j);
        figurePos = glm::vec3(c.x, heightAt(c.x, c.y), c.y);
        // 面朝走廊（背对玩家前进方向）
        int di = kDirs[bestDir][0], dj = kDirs[bestDir][1];
        figureYaw = std::atan2(static_cast<float>(dj), static_cast<float>(di)) + kPi * 0.5f;
    }

    buildAnchors(exitCell, doorCell, redSeed, darkSeed, slopeRuns);
}

// ---------------------------------------------------------------------------
void Level::carveMaze(uint32_t seed)
{
    std::mt19937 rng(seed);
    std::vector<unsigned char> visited(static_cast<size_t>(W) * H, 0);
    std::vector<int> stack;

    int si = 1, sj = 1;
    open[si * H + sj] = 1;
    visited[si * H + sj] = 1;
    stack.push_back(si * H + sj);

    int order[4] = {0, 1, 2, 3};
    while (!stack.empty())
    {
        int cur = stack.back();
        int i = cur / H, j = cur % H;
        for (int k = 3; k > 0; --k)
            std::swap(order[k], order[std::uniform_int_distribution<int>(0, k)(rng)]);

        bool pushed = false;
        for (int k = 0; k < 4; ++k)
        {
            int d = order[k];
            int ni = i + kDirs[d][0] * 2, nj = j + kDirs[d][1] * 2;
            if (ni <= 0 || nj <= 0 || ni >= W - 1 || nj >= H - 1)
                continue;
            if (visited[ni * H + nj])
                continue;
            open[(i + kDirs[d][0]) * H + (j + kDirs[d][1])] = 1;
            open[ni * H + nj] = 1;
            visited[ni * H + nj] = 1;
            stack.push_back(ni * H + nj);
            pushed = true;
            break;
        }
        if (!pushed)
            stack.pop_back();
    }

    // 打通部分隔墙，制造环路与更宽的通透感
    for (int n = 0; n < 26; ++n)
    {
        int i = std::uniform_int_distribution<int>(1, W - 2)(rng);
        int j = std::uniform_int_distribution<int>(1, H - 2)(rng);
        if (open[i * H + j])
            continue;
        bool hOpen = isOpen(i - 1, j) && isOpen(i + 1, j);
        bool vOpen = isOpen(i, j - 1) && isOpen(i, j + 1);
        if (hOpen || vOpen)
            open[i * H + j] = 1;
    }
}

void Level::carveRooms(std::vector<int>& rooms)
{
    std::mt19937 rng(2024u);
    for (int n = 0; n < 7; ++n)
    {
        int i = std::uniform_int_distribution<int>(4, W - 5)(rng) | 1;
        int j = std::uniform_int_distribution<int>(4, H - 5)(rng) | 1;
        int half = std::uniform_int_distribution<int>(1, 2)(rng);
        for (int di = -half; di <= half; ++di)
            for (int dj = -half; dj <= half; ++dj)
                if (inBounds(i + di, j + dj))
                    open[(i + di) * H + (j + dj)] = 1;
        rooms.push_back(i * H + j);
    }
}

int Level::straightRunLength(int i, int j, int di, int dj) const
{
    int len = 0;
    while (isOpen(i, j))
    {
        ++len;
        i += di;
        j += dj;
    }
    return len;
}

void Level::carveSlopes(std::vector<int>& slopeRuns)
{
    // 收集所有“笔直走廊”的起点与长度
    struct Run
    {
        int i, j, di, dj, len;
        float dist;
    };
    std::vector<Run> runs;
    for (int i = 1; i < W - 1; ++i)
        for (int j = 1; j < H - 1; ++j)
        {
            if (!isOpen(i, j))
                continue;
            for (int d = 0; d < 4; ++d)
            {
                int di = kDirs[d][0], dj = kDirs[d][1];
                if (isOpen(i - di, j - dj))
                    continue; // 只要真正的起点
                int len = straightRunLength(i, j, di, dj);
                if (len < 8)
                    continue;
                glm::vec2 c = cellCenter(i, j);
                float dist = glm::length(c - glm::vec2(spawnPos.x, spawnPos.z));
                runs.push_back({i, j, di, dj, len, dist});
            }
        }
    // 按离出生点距离排序，取最远的两条做起伏走廊
    std::sort(runs.begin(), runs.end(), [](const Run& a, const Run& b) { return a.dist > b.dist; });

    int picked = 0;
    for (size_t r = 0; r < runs.size() && picked < 2; ++r)
    {
        const Run& run = runs[r];
        bool farFromPicked = true;
        for (int cell : slopeRuns)
        {
            int pi = cell / H, pj = cell % H;
            if (std::abs(pi - run.i) + std::abs(pj - run.j) < 6)
                farFromPicked = false;
        }
        if (!farFromPicked)
            continue;

        float depth = (picked == 0) ? 2.4f : 1.6f;   // 第一条是深下坡，第二条浅
        int n = std::min(run.len, 16);
        for (int k = 0; k < n; ++k)
        {
            int i = run.i + run.di * k;
            int j = run.j + run.dj * k;
            float t = (n <= 1) ? 0.0f : static_cast<float>(k) / (n - 1);
            float hgt = -depth * std::sin(kPi * t);
            int idx = i * H + j;
            hCell[idx] = hgt;
            slopeRuns.push_back(idx);
        }
        ++picked;
    }
}

void Level::computeNodeHeights()
{
    for (int i = 0; i <= W; ++i)
        for (int j = 0; j <= H; ++j)
        {
            float sum = 0.0f;
            int cnt = 0;
            for (int di = -1; di <= 0; ++di)
                for (int dj = -1; dj <= 0; ++dj)
                {
                    int ci = i + di, cj = j + dj;
                    if (isOpen(ci, cj))
                    {
                        sum += hCell[ci * H + cj];
                        ++cnt;
                    }
                }
            hNode[i * (H + 1) + j] = (cnt > 0) ? sum / cnt : 0.0f;
        }
}

float Level::heightAt(float x, float z) const
{
    float u = x / cellSize;
    float v = z / cellSize;
    int i0 = static_cast<int>(std::floor(u));
    int j0 = static_cast<int>(std::floor(v));
    if (i0 < 0) i0 = 0;
    if (j0 < 0) j0 = 0;
    if (i0 >= W) i0 = W - 1;
    if (j0 >= H) j0 = H - 1;
    float fu = u - static_cast<float>(i0);
    float fv = v - static_cast<float>(j0);
    fu = std::min(1.0f, std::max(0.0f, fu));
    fv = std::min(1.0f, std::max(0.0f, fv));

    auto n = [&](int i, int j) { return hNode[i * (H + 1) + j]; };
    float h00 = n(i0, j0), h10 = n(i0 + 1, j0), h01 = n(i0, j0 + 1), h11 = n(i0 + 1, j0 + 1);
    float a = h00 + (h10 - h00) * fu;
    float b = h01 + (h11 - h01) * fu;
    return a + (b - a) * fv;
}

bool Level::collides(const glm::vec3& p, float radius) const
{
    auto solidAt = [&](float x, float z) {
        int i = static_cast<int>(std::floor(x / cellSize));
        int j = static_cast<int>(std::floor(z / cellSize));
        return !isOpen(i, j);
    };
    if (solidAt(p.x, p.z))
        return true;
    if (solidAt(p.x + radius, p.z) || solidAt(p.x - radius, p.z))
        return true;
    if (solidAt(p.x, p.z + radius) || solidAt(p.x, p.z - radius))
        return true;
    return false;
}

// ---------------------------------------------------------------------------
void Level::assignZones(int& redSeedCell, int& darkSeedCell, int& exitCell, int& doorCell)
{
    // 出生格
    int si = static_cast<int>(spawnPos.x / cellSize);
    int sj = static_cast<int>(spawnPos.z / cellSize);
    si = std::min(W - 1, std::max(0, si));
    sj = std::min(H - 1, std::max(0, sj));
    if (!isOpen(si, sj))
    {
        for (int i = 1; i < W - 1; ++i)
            for (int j = 1; j < H - 1; ++j)
                if (isOpen(i, j)) { si = i; sj = j; }
    }

    // BFS 求步数距离
    std::vector<int> dist(static_cast<size_t>(W) * H, -1);
    std::vector<int> q;
    q.push_back(si * H + sj);
    dist[si * H + sj] = 0;
    for (size_t head = 0; head < q.size(); ++head)
    {
        int cur = q[head];
        int i = cur / H, j = cur % H;
        for (int d = 0; d < 4; ++d)
        {
            int ni = i + kDirs[d][0], nj = j + kDirs[d][1];
            if (!isOpen(ni, nj))
                continue;
            int nidx = ni * H + nj;
            if (dist[nidx] >= 0)
                continue;
            dist[nidx] = dist[cur] + 1;
            q.push_back(nidx);
        }
    }

    // 最远的格子当红色维护区
    int best = -1, bestD = -1;
    for (int idx : q)
    {
        if (dist[idx] > bestD) { bestD = dist[idx]; best = idx; }
    }
    redSeedCell = best;

    // 另一个方向的远处格子当失明区
    int best2 = -1, best2Score = -1;
    for (int idx : q)
    {
        int i = idx / H, j = idx % H;
        int ri = redSeedCell / H, rj = redSeedCell % H;
        int sep = std::abs(i - ri) + std::abs(j - rj);
        if (sep < 10)
            continue;
        int score = dist[idx] + sep;
        if (score > best2Score) { best2Score = score; best2 = idx; }
    }
    darkSeedCell = (best2 >= 0) ? best2 : best;

    // 死胡同：出口牌与门
    std::vector<int> deadEnds;
    for (int i = 1; i < W - 1; ++i)
        for (int j = 1; j < H - 1; ++j)
            if (isOpen(i, j))
            {
                int nb = 0;
                for (int d = 0; d < 4; ++d)
                    if (isOpen(i + kDirs[d][0], j + kDirs[d][1]))
                        ++nb;
                if (nb == 1)
                    deadEnds.push_back(i * H + j);
            }
    std::sort(deadEnds.begin(), deadEnds.end(), [&](int a, int b) { return dist[a] > dist[b]; });
    exitCell = deadEnds.empty() ? -1 : deadEnds.front();
    doorCell = deadEnds.size() > 1 ? deadEnds[1] : -1;

    // 分区着色
    int ri = redSeedCell / H, rj = redSeedCell % H;
    int di = darkSeedCell / H, dj = darkSeedCell % H;
    for (int idx : q)
    {
        int i = idx / H, j = idx % H;
        int cr = std::max(std::abs(i - ri), std::abs(j - rj));
        int cd = std::max(std::abs(i - di), std::abs(j - dj));
        if (cd <= 4)
            zone[idx] = 2;
        else if (cr <= 3)
            zone[idx] = 1;
        else
            zone[idx] = 0;
    }
}

void Level::placeLights()
{
    std::mt19937 rng(777u);
    for (int i = 1; i < W - 1; ++i)
        for (int j = 1; j < H - 1; ++j)
        {
            if (!isOpen(i, j))
                continue;
            // 间隔布置，保证走廊纵深有连续的灯
            bool place = ((i + j) % 3 == 0) || (i % 3 == 1 && j % 3 == 1);
            if (!place)
                continue;
            if (std::uniform_real_distribution<float>(0.0f, 1.0f)(rng) < 0.18f)
                continue;

            glm::vec2 c = cellCenter(i, j);
            float y = heightAt(c.x, c.y) + kCeilH - 0.16f;
            Light L;
            L.pos = glm::vec3(c.x, y - 0.10f, c.y);
            L.seed = static_cast<float>(i * 97 + j * 31) * 0.017f + 1.0f;
            L.zone = zone[i * H + j];
            L.badness = 0.22f + 0.55f * hashf(L.seed * 1.7f);
            L.dim = 0.80f + 0.20f * hashf(L.seed * 2.9f);
            if (L.zone == 1)
            {
                L.color = glm::vec3(1.0f, 0.20f, 0.14f);
                L.intensity = 3.0f;
                L.badness = 0.55f + 0.35f * hashf(L.seed * 1.7f);
                L.dim *= 0.70f;
            }
            else if (L.zone == 2)
            {
                L.color = glm::vec3(0.60f, 0.78f, 0.88f);
                L.intensity = 1.7f;
                L.badness = 0.85f;
                L.dim *= 0.30f;
            }
            else
            {
                L.color = glm::vec3(1.0f, 0.95f, 0.78f);
                L.intensity = 4.2f;
            }
            lights.push_back(L);
        }
}

// ---------------------------------------------------------------------------
void Level::emplaceQuad(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c,
                        const glm::vec3& d, const glm::vec3& wantNormal, float mat,
                        float seed, float zoneId, glm::vec2 uvA, glm::vec2 uvB,
                        glm::vec2 uvC, glm::vec2 uvD)
{
    glm::vec3 p[4] = {a, b, c, d};
    glm::vec2 uv[4] = {uvA, uvB, uvC, uvD};
    glm::vec3 n = glm::cross(b - a, c - a);
    if (glm::dot(n, wantNormal) < 0.0f)
    {
        std::swap(p[1], p[3]);
        std::swap(uv[1], uv[3]);
    }
    for (int t = 0; t < 2; ++t)
    {
        int i0 = 0, i1 = t + 1, i2 = t + 2;
        glm::vec3 e1 = p[i1] - p[i0];
        glm::vec3 e2 = p[i2] - p[i0];
        glm::vec3 nn = glm::normalize(glm::cross(e1, e2));
        if (glm::dot(nn, wantNormal) < 0.0f)
            nn = -nn;
        Vertex v;
        v.normal = nn;
        v.mat = mat;
        v.seed = seed;
        v.zone = zoneId;
        v.pos = p[i0]; v.uv = uv[i0]; mesh.push_back(v);
        v.pos = p[i1]; v.uv = uv[i1]; mesh.push_back(v);
        v.pos = p[i2]; v.uv = uv[i2]; mesh.push_back(v);
    }
}

void Level::buildGeometry()
{
    const float cs = cellSize;
    auto nodeH = [&](int i, int j) { return hNode[i * (H + 1) + j]; };

    for (int i = 0; i < W; ++i)
        for (int j = 0; j < H; ++j)
        {
            if (!isOpen(i, j))
                continue;
            float seed = hashf(static_cast<float>(i * 131 + j * 17));
            float zid = static_cast<float>(zone[i * H + j]);

            glm::vec3 p00(i * cs, nodeH(i, j), j * cs);
            glm::vec3 p10((i + 1) * cs, nodeH(i + 1, j), j * cs);
            glm::vec3 p11((i + 1) * cs, nodeH(i + 1, j + 1), (j + 1) * cs);
            glm::vec3 p01(i * cs, nodeH(i, j + 1), (j + 1) * cs);
            glm::vec3 up(0, 1, 0);

            // 地面 / 天花板
            emplaceQuad(p00, p10, p11, p01, up, 0.0f, seed, zid);
            bool gap = (seed > 0.945f) && (zone[i * H + j] != 0);
            float lift = gap ? 0.55f : 0.0f;
            glm::vec3 c00 = p00 + glm::vec3(0, kCeilH + lift, 0);
            glm::vec3 c10 = p10 + glm::vec3(0, kCeilH + lift, 0);
            glm::vec3 c11 = p11 + glm::vec3(0, kCeilH + lift, 0);
            glm::vec3 c01 = p01 + glm::vec3(0, kCeilH + lift, 0);
            if (gap)
            {
                // 天花板凹陷：底部是看不见的黑色空腔，四周补上裙板
                emplaceQuad(c00, c01, c11, c10, glm::vec3(0, -1, 0), 7.0f, seed, zid);
                glm::vec3 t00 = p00 + glm::vec3(0, kCeilH, 0);
                glm::vec3 t10 = p10 + glm::vec3(0, kCeilH, 0);
                glm::vec3 t11 = p11 + glm::vec3(0, kCeilH, 0);
                glm::vec3 t01 = p01 + glm::vec3(0, kCeilH, 0);
                emplaceQuad(c00, c10, t10, t00, glm::vec3(0, 0, -1), 1.0f, seed, zid);
                emplaceQuad(c10, c11, t11, t10, glm::vec3(1, 0, 0), 1.0f, seed, zid);
                emplaceQuad(c11, c01, t01, t11, glm::vec3(0, 0, 1), 1.0f, seed, zid);
                emplaceQuad(c01, c00, t00, t01, glm::vec3(-1, 0, 0), 1.0f, seed, zid);
            }
            else
            {
                emplaceQuad(c00, c10, c11, c01, glm::vec3(0, -1, 0), 2.0f, seed, zid);
            }

            // 四邻墙体
            struct Side
            {
                int di, dj;
                glm::vec3 a, b;      // 底边（逆时针看向内侧）
                glm::vec3 normal;
            } sides[4] = {
                {-1, 0, p00, p01, glm::vec3(1, 0, 0)},
                {1, 0, p10, p11, glm::vec3(-1, 0, 0)},
                {0, -1, p00, p10, glm::vec3(0, 0, 1)},
                {0, 1, p11, p01, glm::vec3(0, 0, -1)},
            };
            for (const Side& s : sides)
            {
                if (isOpen(i + s.di, j + s.dj))
                    continue;
                                glm::vec3 a = s.a, b = s.b;
                glm::vec3 a2 = a + glm::vec3(0, kCeilH, 0);
                glm::vec3 b2 = b + glm::vec3(0, kCeilH, 0);
                emplaceQuad(a, b, b2, a2, s.normal, 1.0f, seed, zid);
            }
        }

    // 荧光灯管（发光面朝下）
    for (const Light& L : lights)
    {
        float halfA = 0.95f, halfB = 0.16f;
        int ci = static_cast<int>(L.pos.x / cs);
        int cj = static_cast<int>(L.pos.z / cs);
        bool alongX = isOpen(ci - 1, cj) || isOpen(ci + 1, cj);
        float ax = alongX ? halfA : halfB;
        float az = alongX ? halfB : halfA;
        float y = L.pos.y + 0.06f;
        glm::vec3 a(L.pos.x - ax, y, L.pos.z - az);
        glm::vec3 b(L.pos.x + ax, y, L.pos.z - az);
        glm::vec3 c(L.pos.x + ax, y, L.pos.z + az);
        glm::vec3 d(L.pos.x - ax, y, L.pos.z + az);
        emplaceQuad(a, b, c, d, glm::vec3(0, -1, 0), 3.0f, L.seed, static_cast<float>(L.zone));
        // 灯槽外框（暗色边）
        float f = 0.06f;
        glm::vec3 f0(L.pos.x - ax - f, y + 0.035f, L.pos.z - az - f);
        glm::vec3 f1(L.pos.x + ax + f, y + 0.035f, L.pos.z - az - f);
        glm::vec3 f2(L.pos.x + ax + f, y + 0.035f, L.pos.z + az + f);
        glm::vec3 f3(L.pos.x - ax - f, y + 0.035f, L.pos.z + az + f);
        emplaceQuad(f0, f1, f2, f3, glm::vec3(0, -1, 0), 7.0f, L.seed, static_cast<float>(L.zone));
    }

    // 安全出口牌 / 门：都挂在死胡同尽头的墙上
    auto mountOnDeadEndWall = [&](int cell, bool sign) {
        if (cell < 0)
            return;
        int i = cell / H, j = cell % H;
        int od = -1;
        for (int d = 0; d < 4; ++d)
            if (isOpen(i + kDirs[d][0], j + kDirs[d][1]))
            {
                od = d;
                break;
            }
        if (od < 0)
            return;
        {
            // 走廊尽头的墙：与唯一开口方向相反
            int di = -kDirs[od][0], dj = -kDirs[od][1];

            glm::vec3 dir(static_cast<float>(di), 0.0f, static_cast<float>(dj)); // 指向墙
            glm::vec3 right(-dir.z, 0.0f, dir.x);                                // 墙面水平轴
            glm::vec2 c = cellCenter(i, j);
            float baseY = heightAt(c.x, c.y);
            glm::vec3 wallCenter(c.x + dir.x * (cs * 0.5f - 0.03f), baseY,
                                 c.y + dir.z * (cs * 0.5f - 0.03f));

            if (sign)
            {
                float w = 0.55f, h = 0.20f, yc = 2.30f;
                glm::vec3 a = wallCenter - right * w + glm::vec3(0, yc - h, 0);
                glm::vec3 b = wallCenter + right * w + glm::vec3(0, yc - h, 0);
                glm::vec3 cc = b + glm::vec3(0, 2 * h, 0);
                glm::vec3 dd = a + glm::vec3(0, 2 * h, 0);
                emplaceQuad(a, b, cc, dd, -dir, 4.0f, 0.37f, 0.0f,
                            glm::vec2(0, 0), glm::vec2(1, 0), glm::vec2(1, 1), glm::vec2(0, 1));
                // 牌子外围一圈暗色背板
                glm::vec3 a2 = a - right * 0.06f + glm::vec3(0, -0.06f, 0) + dir * 0.012f;
                glm::vec3 b2 = b + right * 0.06f + glm::vec3(0, -0.06f, 0) + dir * 0.012f;
                glm::vec3 c2 = cc + right * 0.06f + glm::vec3(0, 0.06f, 0) + dir * 0.012f;
                glm::vec3 d2 = dd - right * 0.06f + glm::vec3(0, 0.06f, 0) + dir * 0.012f;
                emplaceQuad(a2, b2, c2, d2, -dir, 7.0f, 0.5f, 0.0f);
            }
            else
            {
                float w = 0.60f, h = 2.05f;
                glm::vec3 a = wallCenter - right * w + glm::vec3(0, 0.02f, 0);
                glm::vec3 b = wallCenter + right * w + glm::vec3(0, 0.02f, 0);
                glm::vec3 cc = b + glm::vec3(0, h, 0);
                glm::vec3 dd = a + glm::vec3(0, h, 0);
                emplaceQuad(a, b, cc, dd, -dir, 6.0f, 0.21f, static_cast<float>(zone[i * H + j]),
                            glm::vec2(0, 0), glm::vec2(1, 0), glm::vec2(1, 1), glm::vec2(0, 1));
                // 门框四条边
                float m = 0.07f;
                emplaceQuad(a - right * m, a, dd, dd - right * m, -dir, 7.0f, 0.9f,
                            static_cast<float>(zone[i * H + j]));
                emplaceQuad(b, b + right * m, cc + right * m, cc, -dir, 7.0f, 0.9f,
                            static_cast<float>(zone[i * H + j]));
                emplaceQuad(dd, cc, cc + glm::vec3(0, m, 0), dd + glm::vec3(0, m, 0), -dir, 7.0f, 0.9f,
                            static_cast<float>(zone[i * H + j]));
            }
        }
    };
    mountOnDeadEndWall(exitCell_, true);
    mountOnDeadEndWall(doorCell_, false);
}

void Level::buildFigure()
{
    // 细长的人影：躯干 + 头，纯粹的黑色剪影，没有五官与四肢细节
    figureMesh.clear();
    auto box = [&](glm::vec3 mn, glm::vec3 mx) {
        glm::vec3 p000(mn.x, mn.y, mn.z), p100(mx.x, mn.y, mn.z);
        glm::vec3 p110(mx.x, mn.y, mx.z), p010(mn.x, mn.y, mx.z);
        glm::vec3 p001(mn.x, mx.y, mn.z), p101(mx.x, mx.y, mn.z);
        glm::vec3 p111(mx.x, mx.y, mx.z), p011(mn.x, mx.y, mx.z);
        auto quad = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d, glm::vec3 n) {
            glm::vec3 pts[3][3] = {{a, b, c}, {a, c, d}};
            for (auto& tri : pts)
                for (int k = 0; k < 3; ++k)
                {
                    Vertex v;
                    v.pos = tri[k];
                    v.normal = n;
                    v.uv = glm::vec2(0);
                    v.mat = 5.0f;
                    v.seed = 0.0f;
                    v.zone = 0.0f;
                    figureMesh.push_back(v);
                }
        };
        quad(p000, p010, p110, p100, glm::vec3(0, -1, 0));
        quad(p001, p101, p111, p011, glm::vec3(0, 1, 0));
        quad(p000, p100, p101, p001, glm::vec3(0, 0, -1));
        quad(p010, p011, p111, p110, glm::vec3(0, 0, 1));
        quad(p000, p001, p011, p010, glm::vec3(-1, 0, 0));
        quad(p100, p110, p111, p101, glm::vec3(1, 0, 0));
    };
    box(glm::vec3(-0.22f, 0.50f, -0.12f), glm::vec3(0.22f, 1.84f, 0.12f)); // 躯干
    box(glm::vec3(-0.115f, 1.82f, -0.10f), glm::vec3(0.115f, 2.10f, 0.10f)); // 头
}

// ---------------------------------------------------------------------------
void Level::buildAnchors(int exitCell, int doorCell, int redSeedCell, int darkSeedCell,
                         const std::vector<int>& slopeRuns)
{
    anchors.clear();
    auto poseAt = [&](int i, int j, glm::vec3 dir, float pitch) {
        glm::vec2 c = cellCenter(i, j);
        Pose p;
        p.eye = glm::vec3(c.x, heightAt(c.x, c.y) + 1.66f, c.y);
        dir.y = 0.0f;
        if (glm::length(dir) < 1e-4f)
            dir = glm::vec3(0, 0, 1);
        dir = glm::normalize(dir);
        p.yaw = glm::degrees(std::atan2(dir.z, dir.x));
        p.pitch = pitch;
        return p;
    };

    // 1. 出生点大厅，朝最长视线方向
    {
        int i = static_cast<int>(spawnPos.x / cellSize);
        int j = static_cast<int>(spawnPos.z / cellSize);
        int bestDir = 0, bestLen = -1;
        for (int d = 0; d < 4; ++d)
        {
            int len = straightRunLength(i, j, kDirs[d][0], kDirs[d][1]);
            if (len > bestLen) { bestLen = len; bestDir = d; }
        }
        glm::vec3 dir(static_cast<float>(kDirs[bestDir][0]), 0, static_cast<float>(kDirs[bestDir][1]));
        anchors.push_back({"01_lobby", "出生点：灯管成排、墙纸发黄的大厅", poseAt(i, j, dir, 0.02f)});
    }

    // 2. 长廊：找视野最长的一条
    {
        int bestI = -1, bestJ = -1, bestD = 0, bestLen = 0;
        for (int i = 1; i < W - 1; ++i)
            for (int j = 1; j < H - 1; ++j)
            {
                if (!isOpen(i, j))
                    continue;
                for (int d = 0; d < 4; ++d)
                {
                    int len = straightRunLength(i, j, kDirs[d][0], kDirs[d][1]);
                    if (len > bestLen)
                    {
                        bestLen = len;
                        bestI = i; bestJ = j; bestD = d;
                    }
                }
            }
        if (bestI >= 0)
        {
            glm::vec3 dir(static_cast<float>(kDirs[bestD][0]), 0, static_cast<float>(kDirs[bestD][1]));
            anchors.push_back({"02_corridor", "笔直长廊：灯管向纵深递减，尽头被雾吞掉", poseAt(bestI, bestJ, dir, 0.0f)});
        }
    }

    // 3. 下坡：起伏走廊的最高点俯视
    if (!slopeRuns.empty())
    {
        int cell = slopeRuns.front();
        int i = cell / H, j = cell % H;
        int dirIdx = 0;
        for (int d = 0; d < 4; ++d)
            if (isOpen(i + kDirs[d][0], j + kDirs[d][1]))
            {
                dirIdx = d;
                break;
            }
        glm::vec3 dir(static_cast<float>(kDirs[dirIdx][0]), 0, static_cast<float>(kDirs[dirIdx][1]));
        anchors.push_back({"03_slope", "下坡走廊：地面向下陷，地毯的湿痕沿坡面延伸", poseAt(i, j, dir, -0.16f)});
    }

    // 4. 转角
    {
        int bestI = -1, bestJ = -1, bestDir = 0;
        for (int i = 1; i < W - 1; ++i)
            for (int j = 1; j < H - 1; ++j)
            {
                if (!isOpen(i, j))
                    continue;
                if (isOpen(i + 1, j) && !isOpen(i - 1, j) && isOpen(i, j + 1) && !isOpen(i, j - 1))
                {
                    bestI = i; bestJ = j; bestDir = 0; // 朝向 +x
                }
                else if (isOpen(i - 1, j) && !isOpen(i + 1, j) && !isOpen(i, j + 1) && isOpen(i, j - 1))
                {
                    if (bestI < 0) { bestI = i; bestJ = j; bestDir = 1; }
                }
            }
        if (bestI >= 0)
        {
            // 朝两条走廊的夹角方向看，把转角的两面墙都框进来
            glm::vec3 dir(static_cast<float>(kDirs[bestDir][0]), 0, static_cast<float>(kDirs[bestDir][1]));
            glm::vec3 side = glm::normalize(glm::cross(glm::vec3(0, 1, 0), dir));
            anchors.push_back({"04_turn", "转角：墙体把视线切掉，只能靠灯位判断方向",
                               poseAt(bestI, bestJ, dir + side * 0.85f, 0.0f)});
        }
    }

    // 5. 红色维护区
    if (redSeedCell >= 0)
    {
        int i = redSeedCell / H, j = redSeedCell % H;
        int d0 = 0;
        for (int d = 0; d < 4; ++d)
            if (isOpen(i + kDirs[d][0], j + kDirs[d][1])) { d0 = d; break; }
        glm::vec3 dir(static_cast<float>(kDirs[d0][0]), 0, static_cast<float>(kDirs[d0][1]));
        anchors.push_back({"05_red_zone", "红色维护区：同样的走廊，换了灯就是另一件事", poseAt(i, j, dir, 0.0f)});
    }

    // 6. 失明区
    if (darkSeedCell >= 0)
    {
        int i = darkSeedCell / H, j = darkSeedCell % H;
        int d0 = 0;
        for (int d = 0; d < 4; ++d)
            if (isOpen(i + kDirs[d][0], j + kDirs[d][1])) { d0 = d; break; }
        glm::vec3 dir(static_cast<float>(kDirs[d0][0]), 0, static_cast<float>(kDirs[d0][1]));
        anchors.push_back({"06_blackout", "失明区：灯几乎不亮，只剩一点冷光压在雾里", poseAt(i, j, dir, 0.03f)});
    }

    // 7. 安全出口牌：站在两格外看它
    if (exitCell >= 0)
    {
        int i = exitCell / H, j = exitCell % H;
        int od = -1;
        for (int d = 0; d < 4; ++d)
            if (isOpen(i + kDirs[d][0], j + kDirs[d][1])) { od = d; break; }
        if (od >= 0)
        {
            int ci = i + kDirs[od][0] * 2, cj = j + kDirs[od][1] * 2;
            if (isOpen(ci, cj))
            {
                glm::vec3 dir(-static_cast<float>(kDirs[od][0]), 0, -static_cast<float>(kDirs[od][1]));
                anchors.push_back({"07_exit_sign", "安全出口牌：唯一亮着的绿色，指向一堵墙", poseAt(ci, cj, dir, 0.06f)});
            }
        }
    }

    // 8. 人影
    {
        int fi = static_cast<int>(figurePos.x / cellSize);
        int fj = static_cast<int>(figurePos.z / cellSize);
        // 找到一条能看见人影的视线（从几格外正对它）
        bool placed = false;
        for (int d = 0; d < 4 && !placed; ++d)
        {
            int ci = fi + kDirs[d][0] * 4, cj = fj + kDirs[d][1] * 4;
            if (!isOpen(ci, cj))
                continue;
            int len = straightRunLength(ci, cj, -kDirs[d][0], -kDirs[d][1]);
            if (len < 4)
                continue;
            glm::vec3 dir(static_cast<float>(-kDirs[d][0]), 0, static_cast<float>(-kDirs[d][1]));
            anchors.push_back({"08_figure", "远处站着一个人形：不追你，也不动", poseAt(ci, cj, dir, 0.0f)});
            placed = true;
        }
        if (!placed)
        {
            int ci = fi, cj = fj;
            anchors.push_back({"08_figure", "远处站着一个人形：不追你，也不动", poseAt(ci, cj, glm::vec3(0, 0, 1), 0.0f)});
        }
    }

    // 9. 天花板：抬头看灯槽/凹陷
    {
        int i = static_cast<int>(spawnPos.x / cellSize);
        int j = static_cast<int>(spawnPos.z / cellSize);
        if (!lights.empty())
        {
            // 取离出生点最近的灯所在的格子，站两格外抬头
            float best = 1e9f;
            int bi = i, bj = j;
            for (const Light& L : lights)
            {
                glm::vec2 c(L.pos.x, L.pos.z);
                float d = glm::length(c - glm::vec2(spawnPos.x, spawnPos.z));
                if (d < best && d > 6.0f) { best = d; bi = static_cast<int>(L.pos.x / cellSize); bj = static_cast<int>(L.pos.z / cellSize); }
            }
            glm::vec3 dir = glm::vec3(spawnPos.x, 0, spawnPos.z) - glm::vec3(cellCenter(bi, bj).x, 0, cellCenter(bi, bj).y);
            anchors.push_back({"09_ceiling", "抬头：灯槽、水渍与一块微微塌陷的天花板", poseAt(bi, bj, dir, 0.62f)});
        }
    }

    // 10. 门
    if (doorCell >= 0)
    {
        int i = doorCell / H, j = doorCell % H;
        int od = -1;
        for (int d = 0; d < 4; ++d)
            if (isOpen(i + kDirs[d][0], j + kDirs[d][1])) { od = d; break; }
        if (od >= 0)
        {
            int ci = i + kDirs[od][0] * 2, cj = j + kDirs[od][1] * 2;
            if (isOpen(ci, cj))
            {
                glm::vec3 dir(-static_cast<float>(kDirs[od][0]), 0, -static_cast<float>(kDirs[od][1]));
                anchors.push_back({"10_door", "走廊尽头的门：锁着，也没有把手", poseAt(ci, cj, dir, 0.02f)});
            }
        }
    }
}

Stats Level::stats() const
{
    Stats st{};
    for (int i = 0; i < W; ++i)
        for (int j = 0; j < H; ++j)
        {
            if (!isOpen(i, j))
                continue;
            ++st.openCells;
            int nb = 0;
            bool openX = false, openZ = false;
            for (int d = 0; d < 4; ++d)
                if (isOpen(i + kDirs[d][0], j + kDirs[d][1]))
                {
                    ++nb;
                    if (kDirs[d][0] != 0) openX = true;
                    else openZ = true;
                }
            if (nb >= 3) ++st.branches;
            if (nb == 2 && openX && openZ) ++st.corners;
            if (nb == 1) ++st.deadEnds;
            if (std::abs(hCell[i * H + j]) > 0.35f) ++st.rampCells;
        }
    // 直线走廊段数：统计长度 >= 3 的“起点”
    for (int i = 0; i < W; ++i)
        for (int j = 0; j < H; ++j)
        {
            if (!isOpen(i, j))
                continue;
            for (int d = 0; d < 4; ++d)
                if (!isOpen(i - kDirs[d][0], j - kDirs[d][1]) &&
                    straightRunLength(i, j, kDirs[d][0], kDirs[d][1]) >= 3)
                    ++st.corridorRuns;
        }
    st.lights = static_cast<int>(lights.size());
    st.vertices = static_cast<int>(mesh.size() + figureMesh.size());
    return st;
}
