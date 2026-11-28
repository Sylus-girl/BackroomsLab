// =====================================================================================
//  Level.h  ——  随机“后室”关卡的生成、几何构建、光照与碰撞查询
// =====================================================================================
#ifndef LEVEL_H
#define LEVEL_H

#include "Common.h"

// 场景顶点格式：位置 / 法线 / UV / 预烘焙 AO
struct SceneVertex
{
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec2 uv;
    float     ao;
};

struct Mesh
{
    GLuint  vao = 0;
    GLuint  vbo = 0;
    GLsizei count = 0;
};

// 荧光灯（灯具格子 + 点光源）
struct Lamp
{
    glm::vec3 lightPos{ 0.0f };      // 点光源位置
    glm::vec3 color{ 1.0f, 0.95f, 0.82f };
    float baseIntensity = 2.0f;      // 基础亮度
    float intensity = 2.0f;          // 当前亮度（含闪烁）
    float phase = 0.0f;
    int   type = 0;                  // 0 稳定 / 1 闪烁 / 2 熄灭 / 3 应急红灯
    int   gx = 0, gy = 0;
    glm::vec3 panelCenter{ 0.0f };
    glm::vec2 panelHalf{ 0.62f, 0.18f };
    float panelYaw = 0.0f;           // 0: 长边沿 X, 90°: 长边沿 Z
};

class Level
{
public:
    // ---------- 生成与构建 ----------
    void generate(uint32_t seed);
    void buildStaticMeshes();
    void buildPanelMesh();
    void destroyGl();

    // ---------- 每帧更新灯光闪烁 ----------
    void updateLights(float time, float dt, bool reduceFlicker);

    // ---------- 网格查询 ----------
    int gw() const { return m_gw; }
    int gh() const { return m_gh; }
    float cellSize() const { return m_cell; }
    float worldWidth() const { return m_gw * m_cell; }
    float worldDepth() const { return m_gh * m_cell; }

    bool  solidCell(int gx, int gy) const;
    bool  solidAtWorld(float x, float z) const;
    bool  canStand(float x, float z, float radius) const;
    float floorHeightAt(float x, float z) const;
    float ceilingHeightAt(float x, float z) const { return floorHeightAt(x, z) + cfg::kCeilingHeight; }
    float cellHeight(int gx, int gy) const { return m_cellH[(size_t)gy * m_gw + gx]; }
    float wx(int i) const { return m_originX + (float)i * m_cell; }
    float wz(int j) const { return m_originZ + (float)j * m_cell; }
    float vh(int i, int j) const { return m_vertH[(size_t)j * (m_gw + 1) + i]; }
    glm::vec3 cellCenter(int gx, int gy) const;

    // ---------- 数据 ----------
    std::vector<Lamp> lamps;
    Mesh meshWalls, meshFloor, meshCeil;   // 合并后的静态几何
    Mesh meshPanelUnit;                    // 单位灯板（每帧按灯具绘制）
    Mesh meshDecals;                       // 脚印贴花

    uint32_t  seed = 0;
    glm::vec3 spawnPos{ 0.0f };
    float     spawnYaw = 0.0f;

    // 脚印痕迹（供截图机位使用）
    glm::vec3 trailStart{ 0.0f };
    glm::vec3 trailDir{ 1.0f, 0.0f, 0.0f };

    // 关卡统计（用于控制台与说明文档）
    int   statPassages = 0;      // 走廊段数（节点间通道）
    int   statTurns = 0;         // 转角处数量
    int   statJunctions = 0;     // 分支路口（度 >= 3）
    int   statDeadEnds = 0;      // 死胡同
    int   statSlopeCells = 0;    // 位于坡道上的格子数
    int   statOpenCells = 0;
    float statHeightDrop = 0.0f; // 最大落差(米)

private:
    // 生成步骤
    void carveMaze();
    void computeHeights();
    void placeLamps();
    void computeStats();
    void buildFootprints(std::vector<SceneVertex>& out);

    float vertexAO(int i, int j) const;
    bool  nodeOpen(int nx, int ny) const;

    void addQuad(std::vector<SceneVertex>& out,
                 const glm::vec3& p0, const glm::vec3& p1, const glm::vec3& p2, const glm::vec3& p3,
                 const glm::vec3& n,
                 const glm::vec2& uv0, const glm::vec2& uv1,
                 const glm::vec2& uv2, const glm::vec2& uv3,
                 float ao0, float ao1, float ao2, float ao3) const;

    void buildMeshInternal(const std::vector<SceneVertex>& verts, Mesh& mesh);

private:
    int   m_gw = cfg::kGridW;
    int   m_gh = cfg::kGridH;
    float m_cell = cfg::kCellSize;
    float m_originX = 0.0f;
    float m_originZ = 0.0f;

    std::vector<unsigned char> m_solid;    // gw*gh，1 = 实心
    std::vector<float> m_cellH;            // 每个格子的地面高度
    std::vector<float> m_vertH;            // (gw+1)*(gh+1) 顶点高度
    std::vector<float> m_nodeH;            // 逻辑节点高度
    std::vector<int>   m_dist;             // 相对出生点的走廊距离

    int m_startNodeX = 0;
    int m_startNodeY = 0;

    std::mt19937 m_rng;
};

#endif // LEVEL_H
