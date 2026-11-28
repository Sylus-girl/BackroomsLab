// =====================================================================================
//  Level.cpp  ——  随机迷宫生成 / 高程与坡道 / 静态几何合并 / 荧光灯与点光源 / 碰撞查询
// =====================================================================================
#include "Level.h"
#include <cstddef>

namespace
{
    inline float clampf(float v, float lo, float hi)
    {
        return v < lo ? lo : (v > hi ? hi : v);
    }

    inline float rand01(std::mt19937& r)
    {
        return (float)(r() >> 8) / 16777216.0f;      // [0,1)
    }

    inline int randInt(std::mt19937& r, int n)
    {
        return n <= 0 ? 0 : (int)(r() % (uint32_t)n);
    }

    inline uint32_t hashU32(uint32_t x)
    {
        x ^= x >> 16; x *= 0x7feb352dU;
        x ^= x >> 15; x *= 0x846ca68bU;
        x ^= x >> 16;
        return x;
    }

    inline float hash01(int x, int y, uint32_t seed)
    {
        uint32_t h = hashU32((uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u ^ seed);
        return (float)(h & 0x00FFFFFFu) / 16777215.0f;
    }

    const int kDirs[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
}

// =====================================================================================
//  关卡生成总流程
// =====================================================================================
void Level::generate(uint32_t seed)
{
    this->seed = seed;
    m_rng.seed(seed);

    m_gw = cfg::kGridW;
    m_gh = cfg::kGridH;
    m_cell = cfg::kCellSize;
    m_originX = -0.5f * (float)m_gw * m_cell;
    m_originZ = -0.5f * (float)m_gh * m_cell;

    m_solid.assign((size_t)m_gw * m_gh, 1);
    m_cellH.assign((size_t)m_gw * m_gh, 0.0f);
    m_vertH.assign((size_t)(m_gw + 1) * (m_gh + 1), 0.0f);

    const int nodeCount = cfg::kMazeNodesX * cfg::kMazeNodesY;
    m_nodeH.assign(nodeCount, 0.0f);
    m_dist.assign(nodeCount, -1);
    lamps.clear();

    m_startNodeX = randInt(m_rng, cfg::kMazeNodesX);
    m_startNodeY = randInt(m_rng, cfg::kMazeNodesY);

    carveMaze();
    computeHeights();
    placeLamps();
    computeStats();

    // ---- 出生点：起始节点中心，朝向第一条开放的走廊 ----
    glm::vec3 c = cellCenter(2 * m_startNodeX + 1, 2 * m_startNodeY + 1);
    spawnPos = glm::vec3(c.x, floorHeightAt(c.x, c.z) + cfg::kEyeHeight, c.z);
    spawnYaw = 0.0f;
    for (int d = 0; d < 4; ++d)
    {
        int nx = 2 * m_startNodeX + 1 + kDirs[d][0];
        int ny = 2 * m_startNodeY + 1 + kDirs[d][1];
        if (nx < 0 || nx >= m_gw || ny < 0 || ny >= m_gh) continue;
        if (m_solid[(size_t)ny * m_gw + nx]) continue;
        spawnYaw = std::atan2((float)kDirs[d][1], (float)kDirs[d][0]) * 180.0f / cfg::kPi;
        break;
    }
}

// =====================================================================================
//  1) 迷宫：所有节点格先挖空，再用深度优先回溯打通通道（保证全连通）
// =====================================================================================
void Level::carveMaze()
{
    const int NX = cfg::kMazeNodesX, NY = cfg::kMazeNodesY;
    auto cellAt = [&](int gx, int gy) { return (size_t)gy * m_gw + gx; };

    for (int ny = 0; ny < NY; ++ny)
        for (int nx = 0; nx < NX; ++nx)
            m_solid[cellAt(2 * nx + 1, 2 * ny + 1)] = 0;

    std::vector<unsigned char> visited((size_t)NX * NY, 0);
    std::vector<std::pair<int, int>> stack;
    stack.reserve((size_t)NX * NY);

    int sx = m_startNodeX, sy = m_startNodeY;
    visited[(size_t)sy * NX + sx] = 1;
    stack.push_back(std::make_pair(sx, sy));

    int guard = 0;
    while (!stack.empty() && guard++ < 200000)
    {
        int cx = stack.back().first;
        int cy = stack.back().second;

        int cand[4]; int nc = 0;
        for (int d = 0; d < 4; ++d)
        {
            int nx = cx + kDirs[d][0], ny = cy + kDirs[d][1];
            if (nx < 0 || nx >= NX || ny < 0 || ny >= NY) continue;
            if (visited[(size_t)ny * NX + nx]) continue;
            cand[nc++] = d;
        }
        if (nc == 0) { stack.pop_back(); continue; }

        int d = cand[randInt(m_rng, nc)];
        int nx = cx + kDirs[d][0], ny = cy + kDirs[d][1];
        m_solid[cellAt(2 * cx + 1 + kDirs[d][0], 2 * cy + 1 + kDirs[d][1])] = 0;
        visited[(size_t)ny * NX + nx] = 1;
        stack.push_back(std::make_pair(nx, ny));
    }

    // 额外打通 3~5 处墙，制造环路（不破坏连通性，只是让空间更“绕”）
    int extra = 3 + randInt(m_rng, 3);
    for (int k = 0; k < extra; ++k)
    {
        int nx = randInt(m_rng, NX), ny = randInt(m_rng, NY);
        int d = randInt(m_rng, 4);
        int tx = nx + kDirs[d][0], ty = ny + kDirs[d][1];
        if (tx < 0 || tx >= NX || ty < 0 || ty >= NY) continue;
        m_solid[cellAt(2 * nx + 1 + kDirs[d][0], 2 * ny + 1 + kDirs[d][1])] = 0;
    }

    // 再横向/纵向打通 4 条较长的“直走廊”，让视线能沿走廊延伸到雾里
    // （后室特有的“看不到头的走廊”氛围，同时保证连通性不变）
    int tunnels = 4;
    for (int k = 0; k < tunnels; ++k)
    {
        bool horizontal = (randInt(m_rng, 2) == 0);
        if (horizontal)
        {
            int gy = 2 * randInt(m_rng, NY) + 1;                  // 一条节点行
            int a = randInt(m_rng, NX);
            int b = randInt(m_rng, NX);
            if (a > b) std::swap(a, b);
            if (b - a < 2) b = std::min(NX - 1, a + 2);
            for (int x = 2 * a + 1; x <= 2 * b + 1; ++x) m_solid[cellAt(x, gy)] = 0;
        }
        else
        {
            int gx = 2 * randInt(m_rng, NX) + 1;
            int a = randInt(m_rng, NY);
            int b = randInt(m_rng, NY);
            if (a > b) std::swap(a, b);
            if (b - a < 2) b = std::min(NY - 1, a + 2);
            for (int y = 2 * a + 1; y <= 2 * b + 1; ++y) m_solid[cellAt(gx, y)] = 0;
        }
    }
}

// =====================================================================================
//  2) 高程：以出生点为原点的 BFS 距离 -> 高度场
//     出生点附近是平地，向外一段是连续的缓坡（下坡），最深处是下沉的平地
// =====================================================================================
void Level::computeHeights()
{
    const int NX = cfg::kMazeNodesX, NY = cfg::kMazeNodesY;

    std::fill(m_dist.begin(), m_dist.end(), -1);
    std::vector<int> q;
    q.reserve((size_t)NX * NY);
    int start = m_startNodeY * NX + m_startNodeX;
    m_dist[(size_t)start] = 0;
    q.push_back(start);

    int maxDist = 0;
    for (size_t head = 0; head < q.size(); ++head)
    {
        int cur = q[head];
        int cx = cur % NX, cy = cur / NX;
        for (int d = 0; d < 4; ++d)
        {
            int nx = cx + kDirs[d][0], ny = cy + kDirs[d][1];
            if (nx < 0 || nx >= NX || ny < 0 || ny >= NY) continue;
            int ni = ny * NX + nx;
            if (m_dist[(size_t)ni] != -1) continue;
            if (m_solid[(size_t)(2 * cy + 1 + kDirs[d][1]) * m_gw + (2 * cx + 1 + kDirs[d][0])]) continue;
            m_dist[(size_t)ni] = m_dist[(size_t)cur] + 1;
            maxDist = std::max(maxDist, m_dist[(size_t)ni]);
            q.push_back(ni);
        }
    }

    // 坡道区间：距离 d0 开始下坡，到 d1 到谷底
    int d0 = 3 + randInt(m_rng, 2);
    int d1 = d0 + 6 + randInt(m_rng, 3);
    if (d1 > maxDist) d1 = std::max(d0 + 2, maxDist);
    float drop = 2.1f + 0.85f * rand01(m_rng);

    for (int i = 0; i < NX * NY; ++i)
    {
        int dist = m_dist[(size_t)i] < 0 ? 0 : m_dist[(size_t)i];
        float t = clampf((float)(dist - d0) / (float)(d1 - d0), 0.0f, 1.0f);
        t = t * t * (3.0f - 2.0f * t);       // smoothstep：坡脚与坡顶都平缓
        m_nodeH[(size_t)i] = -drop * t;
    }

    // ---- 每个格子的地面高度 ----
    for (int gy = 0; gy < m_gh; ++gy)
    {
        for (int gx = 0; gx < m_gw; ++gx)
        {
            size_t idx = (size_t)gy * m_gw + gx;
            if (m_solid[idx]) { m_cellH[idx] = 0.0f; continue; }

            float h;
            if ((gx & 1) && (gy & 1))
            {
                h = m_nodeH[(size_t)(gy / 2) * NX + (gx / 2)];
            }
            else if (gx & 1)
            {
                int a = ((gy - 1) / 2) * NX + (gx / 2);
                int b = ((gy + 1) / 2) * NX + (gx / 2);
                h = 0.5f * (m_nodeH[(size_t)a] + m_nodeH[(size_t)b]);
            }
            else
            {
                int a = (gy / 2) * NX + ((gx - 1) / 2);
                int b = (gy / 2) * NX + ((gx + 1) / 2);
                h = 0.5f * (m_nodeH[(size_t)a] + m_nodeH[(size_t)b]);
            }
            m_cellH[idx] = h;
        }
    }

    // ---- 顶点高度 = 相邻开放格高度的平均（保证几何连续 / 无台阶）----
    for (int j = 0; j <= m_gh; ++j)
    {
        for (int i = 0; i <= m_gw; ++i)
        {
            float sum = 0.0f; int n = 0;
            for (int dj = -1; dj <= 0; ++dj)
            {
                for (int di = -1; di <= 0; ++di)
                {
                    int cx = i + di, cy = j + dj;
                    if (cx < 0 || cx >= m_gw || cy < 0 || cy >= m_gh) continue;
                    size_t idx = (size_t)cy * m_gw + cx;
                    if (m_solid[idx]) continue;
                    sum += m_cellH[idx]; ++n;
                }
            }
            m_vertH[(size_t)j * (m_gw + 1) + i] = (n > 0) ? sum / (float)n : 0.0f;
        }
    }
}

// =====================================================================================
//  3) 荧光灯布置：走廊/路口按概率放置；出生点附近强制有灯；最深处放应急红灯
// =====================================================================================
void Level::placeLamps()
{
    auto findLampAt = [&](int gx, int gy) -> int
    {
        for (size_t i = 0; i < lamps.size(); ++i)
            if (lamps[i].gx == gx && lamps[i].gy == gy) return (int)i;
        return -1;
    };

    auto addLamp = [&](int gx, int gy, int type) -> int
    {
        Lamp L;
        L.gx = gx; L.gy = gy;
        glm::vec3 c = cellCenter(gx, gy);
        float ceilY = c.y + cfg::kCeilingHeight;
        L.panelCenter = glm::vec3(c.x, ceilY - 0.07f, c.z);
        L.lightPos = L.panelCenter - glm::vec3(0.0f, 0.22f, 0.0f);

        bool openX = false;
        for (int dx = -1; dx <= 1; dx += 2)
        {
            int nx = gx + dx;
            if (nx >= 0 && nx < m_gw && !m_solid[(size_t)gy * m_gw + nx]) openX = true;
        }
        L.panelYaw = openX ? 0.0f : 90.0f;

        L.phase = rand01(m_rng) * 6.283f;
        L.type = type;
        L.color = glm::vec3(1.0f, 0.955f, 0.80f) * (0.95f + 0.10f * rand01(m_rng));
        L.baseIntensity = 2.3f + 0.6f * rand01(m_rng);
        L.intensity = L.baseIntensity;
        lamps.push_back(L);
        return (int)lamps.size() - 1;
    };

    for (int gy = 1; gy < m_gh - 1; ++gy)
    {
        for (int gx = 1; gx < m_gw - 1; ++gx)
        {
            if (m_solid[(size_t)gy * m_gw + gx]) continue;
            bool isNode = ((gx & 1) && (gy & 1));
            float prob = isNode ? 0.34f : 0.17f;
            if (rand01(m_rng) > prob) continue;

            float t = rand01(m_rng);
            int type = 0;
            if (t < 0.10f) type = 2;          // 坏灯
            else if (t < 0.30f) type = 1;     // 闪烁
            addLamp(gx, gy, type);
        }
    }

    // 出生点灯（保证至少有稳定的两盏灯照亮起始区域）
    int sgx = 2 * m_startNodeX + 1, sgy = 2 * m_startNodeY + 1;
    int idx = findLampAt(sgx, sgy);
    if (idx < 0) idx = addLamp(sgx, sgy, 0);
    lamps[(size_t)idx].type = 0;
    lamps[(size_t)idx].intensity = lamps[(size_t)idx].baseIntensity = 2.8f;

    int nb = 0;
    for (int d = 0; d < 4; ++d)
    {
        int nx = sgx + kDirs[d][0], ny = sgy + kDirs[d][1];
        if (nx < 0 || nx >= m_gw || ny < 0 || ny >= m_gh) continue;
        if (m_solid[(size_t)ny * m_gw + nx]) continue;
        int k = findLampAt(nx, ny);
        if (k < 0) k = addLamp(nx, ny, 0);
        lamps[(size_t)k].type = 0;
        if (++nb >= 2) break;
    }

    // 最深处：应急红灯（低恐元素，给“不该有人来的地方”一个视觉标记）
    int deepest = 0, bestD = -1;
    const int NX = cfg::kMazeNodesX;
    for (int i = 0; i < NX * cfg::kMazeNodesY; ++i)
    {
        if (m_dist[(size_t)i] > bestD) { bestD = m_dist[(size_t)i]; deepest = i; }
    }
    int dgx = 2 * (deepest % NX) + 1, dgy = 2 * (deepest / NX) + 1;
    int ridx = findLampAt(dgx, dgy);
    if (ridx < 0) ridx = addLamp(dgx, dgy, 3);
    lamps[(size_t)ridx].type = 3;
    lamps[(size_t)ridx].color = glm::vec3(1.00f, 0.075f, 0.045f);
    lamps[(size_t)ridx].baseIntensity = 2.10f;
    lamps[(size_t)ridx].intensity = 2.10f;
}

// =====================================================================================
//  4) 统计：走廊段数 / 转角 / 分支 / 死胡同 / 坡道格子
// =====================================================================================
void Level::computeStats()
{
    const int NX = cfg::kMazeNodesX, NY = cfg::kMazeNodesY;

    statOpenCells = 0;
    statPassages = 0;
    for (int gy = 0; gy < m_gh; ++gy)
    {
        for (int gx = 0; gx < m_gw; ++gx)
        {
            if (m_solid[(size_t)gy * m_gw + gx]) continue;
            ++statOpenCells;
            if (((gx & 1) == 0) || ((gy & 1) == 0)) ++statPassages;
        }
    }

    statJunctions = statDeadEnds = statTurns = 0;
    for (int ny = 0; ny < NY; ++ny)
    {
        for (int nx = 0; nx < NX; ++nx)
        {
            int deg = 0, mask = 0;
            for (int d = 0; d < 4; ++d)
            {
                int tx = nx + kDirs[d][0], ty = ny + kDirs[d][1];
                if (tx < 0 || tx >= NX || ty < 0 || ty >= NY) continue;
                if (m_solid[(size_t)(2 * ny + 1 + kDirs[d][1]) * m_gw + (2 * nx + 1 + kDirs[d][0])]) continue;
                ++deg; mask |= (1 << d);
            }
            if (deg >= 3) ++statJunctions;
            else if (deg == 1) ++statDeadEnds;
            else if (deg == 2)
            {
                bool straightX = (mask == 0x3);
                bool straightZ = (mask == 0xC);
                if (!straightX && !straightZ) ++statTurns;
            }
        }
    }

    float minH = 0.0f;
    for (int gy = 0; gy < m_gh; ++gy)
        for (int gx = 0; gx < m_gw; ++gx)
            if (!m_solid[(size_t)gy * m_gw + gx])
                minH = std::min(minH, m_cellH[(size_t)gy * m_gw + gx]);

    statSlopeCells = 0;
    for (int gy = 0; gy < m_gh; ++gy)
        for (int gx = 0; gx < m_gw; ++gx)
        {
            if (m_solid[(size_t)gy * m_gw + gx]) continue;
            float h = m_cellH[(size_t)gy * m_gw + gx];
            if (h < -0.06f && h > minH + 0.06f) ++statSlopeCells;
        }
    statHeightDrop = -minH;
}

// =====================================================================================
//  查询
// =====================================================================================
bool Level::solidCell(int gx, int gy) const
{
    if (gx < 0 || gx >= m_gw || gy < 0 || gy >= m_gh) return true;
    return m_solid[(size_t)gy * m_gw + gx] != 0;
}

bool Level::solidAtWorld(float x, float z) const
{
    int gx = (int)std::floor((x - m_originX) / m_cell);
    int gy = (int)std::floor((z - m_originZ) / m_cell);
    return solidCell(gx, gy);
}

bool Level::canStand(float x, float z, float r) const
{
    const float e = 0.004f;
    if (solidAtWorld(x, z)) return false;
    if (solidAtWorld(x - r + e, z - r + e)) return false;
    if (solidAtWorld(x + r - e, z - r + e)) return false;
    if (solidAtWorld(x - r + e, z + r - e)) return false;
    if (solidAtWorld(x + r - e, z + r - e)) return false;
    return true;
}

float Level::floorHeightAt(float x, float z) const
{
    float fx = (x - m_originX) / m_cell;
    float fz = (z - m_originZ) / m_cell;
    int i = (int)std::floor(fx);
    int j = (int)std::floor(fz);
    float u = fx - (float)i;
    float v = fz - (float)j;
    i = std::max(0, std::min(m_gw - 1, i));
    j = std::max(0, std::min(m_gh - 1, j));

    float h00 = vh(i, j), h10 = vh(i + 1, j), h01 = vh(i, j + 1), h11 = vh(i + 1, j + 1);
    float a = h00 + (h10 - h00) * u;
    float b = h01 + (h11 - h01) * u;
    return a + (b - a) * v;
}

glm::vec3 Level::cellCenter(int gx, int gy) const
{
    float x = wx(gx) + 0.5f * m_cell;
    float z = wz(gy) + 0.5f * m_cell;
    return glm::vec3(x, floorHeightAt(x, z), z);
}

bool Level::nodeOpen(int nx, int ny) const
{
    if (nx < 0 || nx >= cfg::kMazeNodesX || ny < 0 || ny >= cfg::kMazeNodesY) return false;
    return m_solid[(size_t)(2 * ny + 1) * m_gw + (2 * nx + 1)] == 0;
}

float Level::vertexAO(int i, int j) const
{
    int cnt = 0;
    for (int dj = -1; dj <= 0; ++dj)
        for (int di = -1; di <= 0; ++di)
        {
            int cx = i + di, cy = j + dj;
            if (cx < 0 || cx >= m_gw || cy < 0 || cy >= m_gh) continue;
            if (m_solid[(size_t)cy * m_gw + cx]) ++cnt;
        }
    return 1.0f - 0.125f * (float)cnt;
}

// =====================================================================================
//  静态几何构建
// =====================================================================================
void Level::addQuad(std::vector<SceneVertex>& out,
                    const glm::vec3& p0, const glm::vec3& p1,
                    const glm::vec3& p2, const glm::vec3& p3,
                    const glm::vec3& n,
                    const glm::vec2& uv0, const glm::vec2& uv1,
                    const glm::vec2& uv2, const glm::vec2& uv3,
                    float ao0, float ao1, float ao2, float ao3) const
{
    glm::vec3 e1 = p1 - p0;
    glm::vec3 e2 = p2 - p0;
    bool flip = glm::dot(glm::cross(e1, e2), n) < 0.0f;

    glm::vec3 q[4]; glm::vec2 t[4]; float a[4];
    if (!flip)
    {
        q[0] = p0; q[1] = p1; q[2] = p2; q[3] = p3;
        t[0] = uv0; t[1] = uv1; t[2] = uv2; t[3] = uv3;
        a[0] = ao0; a[1] = ao1; a[2] = ao2; a[3] = ao3;
    }
    else
    {
        q[0] = p0; q[1] = p3; q[2] = p2; q[3] = p1;
        t[0] = uv0; t[1] = uv3; t[2] = uv2; t[3] = uv1;
        a[0] = ao0; a[1] = ao3; a[2] = ao2; a[3] = ao1;
    }

    const int order[6] = { 0, 1, 2, 0, 2, 3 };
    for (int k = 0; k < 6; ++k)
    {
        int idx = order[k];
        SceneVertex v;
        v.pos = q[idx];
        v.normal = n;
        v.uv = t[idx];
        v.ao = a[idx];
        out.push_back(v);
    }
}

void Level::buildMeshInternal(const std::vector<SceneVertex>& verts, Mesh& mesh)
{
    if (mesh.vao == 0) glGenVertexArrays(1, &mesh.vao);
    if (mesh.vbo == 0) glGenBuffers(1, &mesh.vbo);

    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(verts.size() * sizeof(SceneVertex)),
                 verts.empty() ? nullptr : verts.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(SceneVertex), (const void*)offsetof(SceneVertex, pos));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(SceneVertex), (const void*)offsetof(SceneVertex, normal));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(SceneVertex), (const void*)offsetof(SceneVertex, uv));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(SceneVertex), (const void*)offsetof(SceneVertex, ao));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    mesh.count = (GLsizei)verts.size();
}

void Level::buildStaticMeshes()
{
    std::vector<SceneVertex> walls, floors, ceils;
    walls.reserve(20000);
    floors.reserve(4000);
    ceils.reserve(4000);

    const float ceilH = cfg::kCeilingHeight;

    // ---------- 地面 + 天花板 ----------
    for (int gy = 0; gy < m_gh; ++gy)
    {
        for (int gx = 0; gx < m_gw; ++gx)
        {
            if (m_solid[(size_t)gy * m_gw + gx]) continue;

            float x0 = wx(gx), x1 = wx(gx + 1);
            float z0 = wz(gy), z1 = wz(gy + 1);
            float h00 = vh(gx, gy), h10 = vh(gx + 1, gy);
            float h11 = vh(gx + 1, gy + 1), h01 = vh(gx, gy + 1);
            float a00 = vertexAO(gx, gy), a10 = vertexAO(gx + 1, gy);
            float a11 = vertexAO(gx + 1, gy + 1), a01 = vertexAO(gx, gy + 1);

            const float ft = 1.7f;      // 地毯 1.7 米一个循环
            addQuad(floors,
                    glm::vec3(x0, h00, z0), glm::vec3(x1, h10, z0),
                    glm::vec3(x1, h11, z1), glm::vec3(x0, h01, z1),
                    glm::vec3(0.0f, 1.0f, 0.0f),
                    glm::vec2(x0 / ft, z0 / ft), glm::vec2(x1 / ft, z0 / ft),
                    glm::vec2(x1 / ft, z1 / ft), glm::vec2(x0 / ft, z1 / ft),
                    a00, a10, a11, a01);

            const float ct = 2.0f;      // 天花板：每格 2 米 = 2x2 块矿棉板
            addQuad(ceils,
                    glm::vec3(x0, h00 + ceilH, z0), glm::vec3(x1, h10 + ceilH, z0),
                    glm::vec3(x1, h11 + ceilH, z1), glm::vec3(x0, h01 + ceilH, z1),
                    glm::vec3(0.0f, -1.0f, 0.0f),
                    glm::vec2(x0 / ct, z0 / ct), glm::vec2(x1 / ct, z0 / ct),
                    glm::vec2(x1 / ct, z1 / ct), glm::vec2(x0 / ct, z1 / ct),
                    a00 * 0.92f, a10 * 0.92f, a11 * 0.92f, a01 * 0.92f);
        }
    }

    // ---------- 墙面（只生成与走廊相邻的可见面）----------
    for (int gy = 0; gy < m_gh; ++gy)
    {
        for (int gx = 0; gx < m_gw; ++gx)
        {
            if (!m_solid[(size_t)gy * m_gw + gx]) continue;

            for (int d = 0; d < 4; ++d)
            {
                int nx = gx + kDirs[d][0], ny = gy + kDirs[d][1];
                if (nx < 0 || nx >= m_gw || ny < 0 || ny >= m_gh) continue;
                if (m_solid[(size_t)ny * m_gw + nx]) continue;

                glm::vec3 b0, b1, n;
                float ao0, ao1;
                if (d == 0)            // +x 面
                {
                    b0 = glm::vec3(wx(gx + 1), vh(gx + 1, gy), wz(gy));
                    b1 = glm::vec3(wx(gx + 1), vh(gx + 1, gy + 1), wz(gy + 1));
                    n = glm::vec3(1, 0, 0);
                    ao0 = vertexAO(gx + 1, gy); ao1 = vertexAO(gx + 1, gy + 1);
                }
                else if (d == 1)       // -x 面
                {
                    b0 = glm::vec3(wx(gx), vh(gx, gy), wz(gy));
                    b1 = glm::vec3(wx(gx), vh(gx, gy + 1), wz(gy + 1));
                    n = glm::vec3(-1, 0, 0);
                    ao0 = vertexAO(gx, gy); ao1 = vertexAO(gx, gy + 1);
                }
                else if (d == 2)       // +z 面
                {
                    b0 = glm::vec3(wx(gx), vh(gx, gy + 1), wz(gy + 1));
                    b1 = glm::vec3(wx(gx + 1), vh(gx + 1, gy + 1), wz(gy + 1));
                    n = glm::vec3(0, 0, 1);
                    ao0 = vertexAO(gx, gy + 1); ao1 = vertexAO(gx + 1, gy + 1);
                }
                else                    // -z 面
                {
                    b0 = glm::vec3(wx(gx), vh(gx, gy), wz(gy));
                    b1 = glm::vec3(wx(gx + 1), vh(gx + 1, gy), wz(gy));
                    n = glm::vec3(0, 0, -1);
                    ao0 = vertexAO(gx, gy); ao1 = vertexAO(gx + 1, gy);
                }

                glm::vec3 t0 = b0 + glm::vec3(0.0f, ceilH, 0.0f);
                glm::vec3 t1 = b1 + glm::vec3(0.0f, ceilH, 0.0f);

                float u0, u1;
                if (d <= 1) { u0 = b0.z / 2.0f; u1 = b1.z / 2.0f; }
                else        { u0 = b0.x / 2.0f; u1 = b1.x / 2.0f; }

                addQuad(walls, b0, b1, t1, t0, n,
                        glm::vec2(u0, 0.0f), glm::vec2(u1, 0.0f),
                        glm::vec2(u1, 1.0f), glm::vec2(u0, 1.0f),
                        ao0, ao1, ao0 * 0.92f + 0.08f, ao1 * 0.92f + 0.08f);
            }
        }
    }

    // 整个关卡最外侧的“封闭外壁”（避免从缝隙看到虚空）：外框格子本身是实心，
    // 它们朝内的面已在上面的循环里生成，因此这里只需补上地板与天花板即可。

    buildMeshInternal(walls, meshWalls);
    buildMeshInternal(floors, meshFloor);
    buildMeshInternal(ceils, meshCeil);

    // ---------- 脚印贴花 ----------
    std::vector<SceneVertex> decals;
    buildFootprints(decals);
    buildMeshInternal(decals, meshDecals);
}

void Level::buildPanelMesh()
{
    std::vector<SceneVertex> v;
    // 单位灯板：XZ 平面，法线朝下，中心在原点
    addQuad(v,
            glm::vec3(-0.5f, 0.0f, -0.5f), glm::vec3(0.5f, 0.0f, -0.5f),
            glm::vec3(0.5f, 0.0f, 0.5f), glm::vec3(-0.5f, 0.0f, 0.5f),
            glm::vec3(0.0f, -1.0f, 0.0f),
            glm::vec2(0.0f, 1.0f), glm::vec2(1.0f, 1.0f),
            glm::vec2(1.0f, 0.0f), glm::vec2(0.0f, 0.0f),
            1.0f, 1.0f, 1.0f, 1.0f);
    buildMeshInternal(v, meshPanelUnit);
}

void Level::buildFootprints(std::vector<SceneVertex>& out)
{
    // 随机选一条走廊，沿路走 12 格，记录折线
    std::vector<int> openCells;
    for (int gy = 1; gy < m_gh - 1; ++gy)
        for (int gx = 1; gx < m_gw - 1; ++gx)
            if (!m_solid[(size_t)gy * m_gw + gx]) openCells.push_back(gy * m_gw + gx);
    if (openCells.empty()) return;

    int cur = openCells[(size_t)randInt(m_rng, (int)openCells.size())];
    int prev = -1;
    std::vector<glm::vec2> pts;
    for (int step = 0; step < 12; ++step)
    {
        int cx = cur % m_gw, cy = cur / m_gw;
        glm::vec3 c = cellCenter(cx, cy);
        pts.push_back(glm::vec2(c.x, c.z));

        int cand[4]; int nc = 0;
        for (int d = 0; d < 4; ++d)
        {
            int nx = cx + kDirs[d][0], ny = cy + kDirs[d][1];
            if (nx < 0 || nx >= m_gw || ny < 0 || ny >= m_gh) continue;
            int ni = ny * m_gw + nx;
            if (m_solid[(size_t)ni]) continue;
            if (ni == prev) continue;
            cand[nc++] = ni;
        }
        if (nc == 0) break;
        prev = cur;
        cur = cand[randInt(m_rng, nc)];
    }
    if (pts.size() < 3) return;

    trailStart = glm::vec3(pts[0].x, 0.0f, pts[0].y);
    glm::vec2 dd = pts[1] - pts[0];
    float dl = glm::length(dd);
    if (dl > 1e-4f)
    {
        dd /= dl;
        trailDir = glm::vec3(dd.x, 0.0f, dd.y);
    }

    int printIdx = 0;
    for (size_t seg = 1; seg < pts.size(); ++seg)
    {
        glm::vec2 a = pts[seg - 1], b = pts[seg];
        glm::vec2 ab = b - a;
        float len = glm::length(ab);
        if (len < 1e-4f) continue;
        glm::vec2 dir = ab / len;
        glm::vec2 right(dir.y, -dir.x);

        for (float s = 0.0f; s < len; s += 0.78f)
        {
            glm::vec2 p = a + dir * s;
            float side = (printIdx & 1) ? 0.072f : -0.072f;
            p += right * side;

            float y = floorHeightAt(p.x, p.y) + 0.008f;
            glm::vec3 fwd(dir.x, 0.0f, dir.y);
            glm::vec3 rt(right.x, 0.0f, right.y);
            glm::vec3 c(p.x, y, p.y);

            glm::vec3 c0 = c - fwd * 0.16f - rt * 0.10f;
            glm::vec3 c1 = c + fwd * 0.16f - rt * 0.10f;
            glm::vec3 c2 = c + fwd * 0.16f + rt * 0.10f;
            glm::vec3 c3 = c - fwd * 0.16f + rt * 0.10f;

            // 注意：贴图的 u 是鞋底"宽度"方向，v 是"长度"方向
            addQuad(out, c0, c1, c2, c3, glm::vec3(0.0f, 1.0f, 0.0f),
                    glm::vec2(0.0f, 0.0f), glm::vec2(0.0f, 1.0f),
                    glm::vec2(1.0f, 1.0f), glm::vec2(1.0f, 0.0f),
                    1.0f, 1.0f, 1.0f, 1.0f);

            ++printIdx;
            if (printIdx >= 24) return;
        }
    }
}

// =====================================================================================
//  灯光闪烁更新
// =====================================================================================
void Level::updateLights(float time, float dt, bool reduceFlicker)
{
    dt = std::min(dt, 0.1f);

    for (size_t i = 0; i < lamps.size(); ++i)
    {
        Lamp& L = lamps[i];
        switch (L.type)
        {
        case 0:   // 稳定（带极轻微的电压波动）
            L.intensity = L.baseIntensity * (0.985f + 0.015f * std::sin(time * 5.3f + L.phase));
            break;

        case 1:   // 接触不良的灯管：阶梯式明暗 + 平滑过渡（避免刺眼频闪）
        {
            float slot = std::floor(time * 4.0f + L.phase * 3.0f);
            float r = hash01((int)slot, (int)i * 17 + 3, 909u);
            float mul = (r < 0.20f) ? 0.03f : ((r < 0.40f) ? 0.38f : 1.0f);
            if (reduceFlicker) mul = 0.55f;
            float target = L.baseIntensity * mul;
            float k = 1.0f - std::exp(-dt * (mul < 0.5f ? 14.0f : 5.0f));
            L.intensity += (target - L.intensity) * k;
            break;
        }

        case 2:   // 坏灯：完全不亮
            L.intensity += (L.baseIntensity * 0.010f - L.intensity) * std::min(1.0f, dt * 4.0f);
            break;

        case 3:   // 应急红灯：缓慢呼吸
            L.intensity = L.baseIntensity * (0.82f + 0.18f * std::sin(time * 1.9f + L.phase));
            break;

        default:
            break;
        }
        L.intensity = std::max(0.0f, L.intensity);
    }
}

// =====================================================================================
//  资源释放
// =====================================================================================
void Level::destroyGl()
{
    Mesh* meshes[5] = { &meshWalls, &meshFloor, &meshCeil, &meshPanelUnit, &meshDecals };
    for (Mesh* m : meshes)
    {
        if (m->vbo) glDeleteBuffers(1, &m->vbo);
        if (m->vao) glDeleteVertexArrays(1, &m->vao);
        m->vbo = m->vao = 0;
        m->count = 0;
    }
}
