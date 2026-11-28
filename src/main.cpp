// =====================================================================================
//  main.cpp  ——  第一人称低恐“后室(Backrooms)”场景
//  计算机图形图像处理上机作业
//
//  操作说明：
//    W/A/S/D      移动            Shift  加速
//    鼠标          转视角           ESC    退出
//    F12          截图(BMP)          F     减弱灯光闪烁（防止不适）
//    R            重新随机生成一层关卡
//
//  运行参数：
//    --shots      自动巡场并输出 6 张场景截图（固定随机种子，便于复现）
//    --seed N     指定关卡随机种子
// =====================================================================================
#include "Common.h"
#include "Shader.h"
#include "Camera.h"
#include "Level.h"
#include "Procedural.h"

#include <filesystem>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

// =====================================================================================
//  全局状态
// =====================================================================================
namespace
{
    GLFWwindow* g_window = nullptr;
    Camera*     g_camera = nullptr;
    Level       g_level;

    Shader*     g_sceneShader = nullptr;
    Shader*     g_decalShader = nullptr;
    Shader*     g_overlayShader = nullptr;
    Shader*     g_postShader = nullptr;

    GLuint      g_texWall = 0, g_texFloor = 0, g_texCeil = 0, g_texLamp = 0, g_texFoot = 0;
    GLuint      g_overlayVao = 0, g_overlayVbo = 0, g_emptyVao = 0;

    std::string g_shaderDir = "shaders/";
    std::string g_shotDir = "screenshots/";

    // ---- 相机状态 ----
    double g_lastMouseX = 0.0, g_lastMouseY = 0.0;
    bool   g_firstMouse = true;
    float  g_walkPhase = 0.0f;
    float  g_bob = 0.0f;
    float  g_moveSpeed = 2.3f;

    // ---- 交互状态 ----
    bool   g_reduceFlicker = false;
    bool   g_screenshotRequest = false;
    bool   g_regenerate = false;

    // ---- 统计 ----
    int    g_frameCount = 0;
    float  g_titleTimer = 0.0f;
    float  g_fpsShown = 0.0f;

    // ---- 光照 uniform 缓存 ----
    GLint  u_ViewProj = -1, u_Model = -1, u_Tex = -1, u_CameraPos = -1;
    GLint  u_NumLights = -1, u_LightPos = -1, u_LightColor = -1;
    GLint  u_Material = -1, u_Emissive = -1;
    GLint  u_FogColor = -1, u_Ambient = -1, u_FogDensity = -1, u_Exposure = -1, u_Time = -1;

    GLint  du_ViewProj = -1, du_Tex = -1, du_Color = -1, du_CameraPos = -1, du_FogColor = -1, du_FogDensity = -1;

    GLint  ou_Pos = -1;   // overlay 只用顶点属性

    GLint  pu_Resolution = -1, pu_Time = -1;

    // ---- 场景常量 ----
    const glm::vec3 kFogColor(0.078f, 0.072f, 0.046f);
    const glm::vec3 kAmbient(0.018f, 0.0175f, 0.014f);
    const float     kExposure = 1.05f;

    // 小地图顶点
    struct OverlayVertex
    {
        glm::vec2 pos;
        glm::vec4 color;
    };
    std::vector<OverlayVertex> g_overlay;

    bool g_useMinimap = true;
}

// =====================================================================================
//  工具函数
// =====================================================================================
static bool fileExists(const std::string& path)
{
    std::ifstream f(path.c_str());
    return f.good();
}

// 与场景着色器完全一致的色调映射，保证 glClearColor 和雾的颜色无缝衔接
static glm::vec3 toneMapGamma(const glm::vec3& c)
{
    glm::vec3 x = c * kExposure;
    x = x / (x + glm::vec3(1.0f));
    return glm::vec3(std::pow(x.x, 1.0f / 2.2f), std::pow(x.y, 1.0f / 2.2f), std::pow(x.z, 1.0f / 2.2f));
}

static float rand01(std::mt19937& r)
{
    return (float)(r() >> 8) / 16777216.0f;
}

// =====================================================================================
//  相机
// =====================================================================================
static void framebufferSizeCallback(GLFWwindow* window, int width, int height)
{
    glViewport(0, 0, width, height);
}

static void mouseCallback(GLFWwindow* window, double xpos, double ypos)
{
    if (g_firstMouse)
    {
        g_lastMouseX = xpos;
        g_lastMouseY = ypos;
        g_firstMouse = false;
    }

    float xoffset = (float)(xpos - g_lastMouseX);
    float yoffset = (float)(g_lastMouseY - ypos);
    g_lastMouseX = xpos;
    g_lastMouseY = ypos;

    // 过滤掉窗口切换造成的巨大跳变
    if (std::fabs(xoffset) > 200.0f || std::fabs(yoffset) > 200.0f) return;
    if (g_camera) g_camera->ProcessMouseMovement(xoffset, yoffset);
}

static void scrollCallback(GLFWwindow* window, double xoffset, double yoffset)
{
    if (g_camera) g_camera->ProcessMouseScroll((float)yoffset);
}

static void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    if (action != GLFW_PRESS) return;

    switch (key)
    {
    case GLFW_KEY_ESCAPE:
        glfwSetWindowShouldClose(window, GLFW_TRUE);
        break;
    case GLFW_KEY_F12:
        g_screenshotRequest = true;
        break;
    case GLFW_KEY_F:
        g_reduceFlicker = !g_reduceFlicker;
        std::cout << "[输入] 灯光闪烁减弱：" << (g_reduceFlicker ? "开" : "关") << std::endl;
        break;
    case GLFW_KEY_R:
        g_regenerate = true;
        break;
    case GLFW_KEY_M:
        g_useMinimap = !g_useMinimap;
        std::cout << "[输入] 小地图：" << (g_useMinimap ? "开" : "关") << std::endl;
        break;
    default:
        break;
    }
}

// 带碰撞的位移：X/Z 两个轴分别试探，实现“贴墙滑动”
static void moveWithCollision(const glm::vec3& delta)
{
    if (!g_camera) return;

    glm::vec3 p = g_camera->Position;
    const float r = cfg::kPlayerRadius;

    float nx = p.x + delta.x;
    if (g_level.canStand(nx, p.z, r)) p.x = nx;

    float nz = p.z + delta.z;
    if (g_level.canStand(p.x, nz, r)) p.z = nz;

    g_camera->Position = p;
}

static void updateCamera(float dt, bool walking)
{
    // ---- 头部起伏 ----
    float bobTarget = walking ? std::sin(g_walkPhase * 2.0f) * 0.032f : 0.0f;
    g_bob += (bobTarget - g_bob) * std::min(1.0f, dt * 9.0f);

    // ---- 高度贴合地面（坡道也能平滑上下）----
    glm::vec3 p = g_camera->Position;
    float ground = g_level.floorHeightAt(p.x, p.z);
    float eyeY = ground + cfg::kEyeHeight + g_bob;

    // 走出边界时兜底（正常情况下碰撞已经拦住）
    if (g_level.solidAtWorld(p.x, p.z))
    {
        p.x = g_level.spawnPos.x;
        p.z = g_level.spawnPos.z;
        ground = g_level.floorHeightAt(p.x, p.z);
        eyeY = ground + cfg::kEyeHeight;
    }

    p.y += (eyeY - p.y) * std::min(1.0f, dt * 14.0f);
    p.y = std::max(ground + 0.35f, std::min(ground + cfg::kCeilingHeight - 0.12f, p.y));
    g_camera->Position = p;
}

// =====================================================================================
//  截图（BMP，24 位）
// =====================================================================================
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
        int32_t  biWidth;
        int32_t  biHeight;
        uint16_t biPlanes;
        uint16_t biBitCount;
        uint32_t biCompression;
        uint32_t biSizeImage;
        int32_t  biXPelsPerMeter;
        int32_t  biYPelsPerMeter;
        uint32_t biClrUsed;
        uint32_t biClrImportant;
    };
#pragma pack(pop)
}

static bool saveBMP(const std::string& path, int w, int h, const std::vector<unsigned char>& bgr)
{
    const int rowSize = ((w * 3) + 3) & ~3;
    const uint32_t imageSize = (uint32_t)(rowSize * h);

    BMPFileHeader fh{};
    fh.bfType = 0x4D42;   // 'BM'
    fh.bfSize = sizeof(BMPFileHeader) + sizeof(BMPInfoHeader) + imageSize;
    fh.bfOffBits = sizeof(BMPFileHeader) + sizeof(BMPInfoHeader);

    BMPInfoHeader ih{};
    ih.biSize = sizeof(BMPInfoHeader);
    ih.biWidth = w;
    ih.biHeight = h;      // 正数：自下而上
    ih.biPlanes = 1;
    ih.biBitCount = 24;
    ih.biCompression = 0;
    ih.biSizeImage = imageSize;

    std::ofstream out(path.c_str(), std::ios::binary);
    if (!out) return false;

    out.write((const char*)&fh, sizeof(fh));
    out.write((const char*)&ih, sizeof(ih));

    std::vector<unsigned char> row((size_t)rowSize, 0);
    for (int y = 0; y < h; ++y)
    {
        const unsigned char* src = bgr.data() + (size_t)y * w * 3;
        std::memcpy(row.data(), src, (size_t)w * 3);
        out.write((const char*)row.data(), rowSize);
    }
    out.close();
    return true;
}

static void captureScreenshot(const std::string& path)
{
    int w = 0, h = 0;
    glfwGetFramebufferSize(g_window, &w, &h);
    if (w <= 0 || h <= 0) return;

    std::vector<unsigned char> pixels((size_t)w * h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, w, h, GL_BGR, GL_UNSIGNED_BYTE, pixels.data());

    if (saveBMP(path, w, h, pixels))
        std::cout << "[截图] 已保存 " << path << "  (" << w << "x" << h << ")" << std::endl;
    else
        std::cout << "[截图] 保存失败 " << path << std::endl;
}

// =====================================================================================
//  GL 初始化
// =====================================================================================
static void initGlResources()
{
    // ---- 程序化纹理 ----
    g_texWall  = proc::upload(proc::wallpaper(512), 512, true);
    g_texFloor = proc::upload(proc::carpet(512), 512, true);
    g_texCeil  = proc::upload(proc::ceilingTile(512), 512, true);
    g_texLamp  = proc::upload(proc::lampPanel(256), 256, false);
    g_texFoot  = proc::upload(proc::footprint(128), 128, false);

    // ---- 着色器（全部从磁盘 .vert/.frag 文件读取）----
    g_sceneShader   = new Shader((g_shaderDir + "scene.vert").c_str(), (g_shaderDir + "scene.frag").c_str());
    g_decalShader   = new Shader((g_shaderDir + "decal.vert").c_str(), (g_shaderDir + "decal.frag").c_str());
    g_overlayShader = new Shader((g_shaderDir + "overlay.vert").c_str(), (g_shaderDir + "overlay.frag").c_str());
    g_postShader    = new Shader((g_shaderDir + "post.vert").c_str(), (g_shaderDir + "post.frag").c_str());

    // ---- uniform 位置缓存 ----
    GLuint sp = g_sceneShader->ID;
    u_ViewProj   = glGetUniformLocation(sp, "uViewProj");
    u_Model      = glGetUniformLocation(sp, "uModel");
    u_Tex        = glGetUniformLocation(sp, "uTex");
    u_CameraPos  = glGetUniformLocation(sp, "uCameraPos");
    u_NumLights  = glGetUniformLocation(sp, "uNumLights");
    u_LightPos   = glGetUniformLocation(sp, "uLightPos");
    u_LightColor = glGetUniformLocation(sp, "uLightColor");
    u_Material   = glGetUniformLocation(sp, "uMaterial");
    u_Emissive   = glGetUniformLocation(sp, "uEmissiveColor");
    u_FogColor   = glGetUniformLocation(sp, "uFogColor");
    u_Ambient    = glGetUniformLocation(sp, "uAmbient");
    u_FogDensity = glGetUniformLocation(sp, "uFogDensity");
    u_Exposure   = glGetUniformLocation(sp, "uExposure");
    u_Time       = glGetUniformLocation(sp, "uTime");

    GLuint dp = g_decalShader->ID;
    du_ViewProj   = glGetUniformLocation(dp, "uViewProj");
    du_Tex        = glGetUniformLocation(dp, "uTex");
    du_Color      = glGetUniformLocation(dp, "uColor");
    du_CameraPos  = glGetUniformLocation(dp, "uCameraPos");
    du_FogColor   = glGetUniformLocation(dp, "uFogColor");
    du_FogDensity = glGetUniformLocation(dp, "uFogDensity");

    GLuint pp = g_postShader->ID;
    pu_Resolution = glGetUniformLocation(pp, "uResolution");
    pu_Time       = glGetUniformLocation(pp, "uTime");

    // ---- 小地图 VAO ----
    glGenVertexArrays(1, &g_overlayVao);
    glGenBuffers(1, &g_overlayVbo);
    glBindVertexArray(g_overlayVao);
    glBindBuffer(GL_ARRAY_BUFFER, g_overlayVbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(OverlayVertex), (const void*)offsetof(OverlayVertex, pos));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(OverlayVertex), (const void*)offsetof(OverlayVertex, color));
    glBindVertexArray(0);

    // 全屏后处理只需要一个空 VAO
    glGenVertexArrays(1, &g_emptyVao);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glEnable(GL_MULTISAMPLE);
}

// =====================================================================================
//  渲染
// =====================================================================================
static void drawScene(float time, int fbw, int fbh)
{
    // ---- 取离相机最近的 kMaxLights 盏灯 ----
    struct LightRef { float d2; int index; };
    std::vector<LightRef> refs;
    refs.reserve(g_level.lamps.size());
    for (size_t i = 0; i < g_level.lamps.size(); ++i)
    {
        const Lamp& L = g_level.lamps[i];
        if (L.intensity < 0.008f) continue;
        float d2 = glm::dot(L.lightPos - g_camera->Position, L.lightPos - g_camera->Position);
        refs.push_back(LightRef{ d2, (int)i });
    }
    std::sort(refs.begin(), refs.end(), [](const LightRef& a, const LightRef& b) { return a.d2 < b.d2; });
    int numLights = (int)std::min<size_t>(refs.size(), (size_t)cfg::kMaxLights);

    float lightPos[cfg::kMaxLights * 3] = { 0.0f };
    float lightColor[cfg::kMaxLights * 3] = { 0.0f };
    for (int i = 0; i < numLights; ++i)
    {
        const Lamp& L = g_level.lamps[(size_t)refs[(size_t)i].index];
        lightPos[i * 3 + 0] = L.lightPos.x;
        lightPos[i * 3 + 1] = L.lightPos.y;
        lightPos[i * 3 + 2] = L.lightPos.z;
        // 颜色 * 当前亮度
        lightColor[i * 3 + 0] = L.color.r * L.intensity;
        lightColor[i * 3 + 1] = L.color.g * L.intensity;
        lightColor[i * 3 + 2] = L.color.b * L.intensity;
    }

    glm::mat4 proj = glm::perspective(glm::radians(g_camera->Zoom),
                                      fbw > 0 && fbh > 0 ? (float)fbw / (float)fbh : 1.0f,
                                      0.05f, 140.0f);
    glm::mat4 view = g_camera->GetViewMatrix();
    glm::mat4 vp = proj * view;
    glm::mat4 identity(1.0f);

    // ---- 主场景 ----
    g_sceneShader->use();
    glUniformMatrix4fv(u_ViewProj, 1, GL_FALSE, glm::value_ptr(vp));
    glUniformMatrix4fv(u_Model, 1, GL_FALSE, glm::value_ptr(identity));
    glUniform3fv(u_CameraPos, 1, glm::value_ptr(g_camera->Position));
    glUniform1i(u_NumLights, numLights);
    glUniform3fv(u_LightPos, cfg::kMaxLights, lightPos);
    glUniform3fv(u_LightColor, cfg::kMaxLights, lightColor);
    glUniform3fv(u_FogColor, 1, glm::value_ptr(kFogColor));
    glUniform3fv(u_Ambient, 1, glm::value_ptr(kAmbient));
    glUniform1f(u_FogDensity, cfg::kFogDensity);
    glUniform1f(u_Exposure, kExposure);
    glUniform1f(u_Time, time);
    glUniform1i(u_Tex, 0);
    glActiveTexture(GL_TEXTURE0);

    // 墙
    glUniform1i(u_Material, cfg::kMatWall);
    glBindTexture(GL_TEXTURE_2D, g_texWall);
    glBindVertexArray(g_level.meshWalls.vao);
    glDrawArrays(GL_TRIANGLES, 0, g_level.meshWalls.count);

    // 地面
    glUniform1i(u_Material, cfg::kMatFloor);
    glBindTexture(GL_TEXTURE_2D, g_texFloor);
    glBindVertexArray(g_level.meshFloor.vao);
    glDrawArrays(GL_TRIANGLES, 0, g_level.meshFloor.count);

    // 天花板
    glUniform1i(u_Material, cfg::kMatCeiling);
    glBindTexture(GL_TEXTURE_2D, g_texCeil);
    glBindVertexArray(g_level.meshCeil.vao);
    glDrawArrays(GL_TRIANGLES, 0, g_level.meshCeil.count);

    // 灯板（自发光，逐盏绘制以便单独控制亮度）
    glUniform1i(u_Material, cfg::kMatLamp);
    glBindTexture(GL_TEXTURE_2D, g_texLamp);
    glBindVertexArray(g_level.meshPanelUnit.vao);
    for (size_t i = 0; i < g_level.lamps.size(); ++i)
    {
        const Lamp& L = g_level.lamps[i];
        float k = (L.baseIntensity > 0.001f) ? (L.intensity / L.baseIntensity) : 0.0f;
        k = std::max(0.0f, std::min(1.2f, k));
        glm::vec3 em = L.color * (0.015f + k * 2.15f);

        glm::mat4 model = glm::translate(glm::mat4(1.0f), L.panelCenter);
        model = glm::rotate(model, glm::radians(L.panelYaw), glm::vec3(0.0f, 1.0f, 0.0f));
        model = glm::scale(model, glm::vec3(L.panelHalf.x * 2.0f, 1.0f, L.panelHalf.y * 2.0f));

        glUniformMatrix4fv(u_Model, 1, GL_FALSE, glm::value_ptr(model));
        glUniform3fv(u_Emissive, 1, glm::value_ptr(em));
        glDrawArrays(GL_TRIANGLES, 0, g_level.meshPanelUnit.count);
    }
    glUniformMatrix4fv(u_Model, 1, GL_FALSE, glm::value_ptr(identity));

    // ---- 脚印贴花 ----
    if (g_level.meshDecals.count > 0)
    {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);

        g_decalShader->use();
        glUniformMatrix4fv(du_ViewProj, 1, GL_FALSE, glm::value_ptr(vp));
        glUniform1i(du_Tex, 0);
        glUniform4f(du_Color, 0.34f, 0.31f, 0.23f, 0.90f);
        glUniform3fv(du_CameraPos, 1, glm::value_ptr(g_camera->Position));
        glUniform3fv(du_FogColor, 1, glm::value_ptr(kFogColor));
        glUniform1f(du_FogDensity, cfg::kFogDensity);
        glBindTexture(GL_TEXTURE_2D, g_texFoot);
        glBindVertexArray(g_level.meshDecals.vao);
        glDrawArrays(GL_TRIANGLES, 0, g_level.meshDecals.count);

        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    glBindVertexArray(0);
}

// 小地图：右上角俯视图（墙体 / 走廊 / 坡道 / 灯 / 玩家）
static void drawMinimap(int fbw, int fbh)
{
    if (!g_useMinimap || fbw <= 0 || fbh <= 0) return;

    const float mm = std::min((float)fbw, (float)fbh) * 0.30f;
    const float margin = 16.0f;
    const float x0 = (float)fbw - mm - margin;
    const float y0 = margin;

    const float wWorld = g_level.worldWidth();
    const float dWorld = g_level.worldDepth();

    auto toNdc = [&](float px, float py) -> glm::vec2
    {
        return glm::vec2(px / (float)fbw * 2.0f - 1.0f, 1.0f - py / (float)fbh * 2.0f);
    };
    auto worldToPx = [&](float wx, float wz) -> glm::vec2
    {
        float u = (wx - g_level.wx(0)) / wWorld;
        float v = (wz - g_level.wz(0)) / dWorld;
        return glm::vec2(x0 + u * mm, y0 + v * mm);
    };

    g_overlay.clear();

    auto addQuadPx = [&](float ax, float ay, float bx, float by, const glm::vec4& color)
    {
        glm::vec2 p00 = toNdc(ax, ay);
        glm::vec2 p10 = toNdc(bx, ay);
        glm::vec2 p11 = toNdc(bx, by);
        glm::vec2 p01 = toNdc(ax, by);
        g_overlay.push_back({ p00, color });
        g_overlay.push_back({ p10, color });
        g_overlay.push_back({ p11, color });
        g_overlay.push_back({ p00, color });
        g_overlay.push_back({ p11, color });
        g_overlay.push_back({ p01, color });
    };
    auto addTriPx = [&](glm::vec2 a, glm::vec2 b, glm::vec2 c, const glm::vec4& color)
    {
        glm::vec2 pa = toNdc(a.x, a.y);
        glm::vec2 pb = toNdc(b.x, b.y);
        glm::vec2 pc = toNdc(c.x, c.y);
        g_overlay.push_back({ pa, color });
        g_overlay.push_back({ pb, color });
        g_overlay.push_back({ pc, color });
    };

    // 底板
    addQuadPx(x0 - 6.0f, y0 - 6.0f, x0 + mm + 6.0f, y0 + mm + 6.0f, glm::vec4(0.02f, 0.02f, 0.025f, 0.78f));
    addQuadPx(x0 - 6.0f, y0 - 6.0f, x0 + mm + 6.0f, y0 - 4.0f, glm::vec4(0.55f, 0.50f, 0.30f, 0.85f));
    addQuadPx(x0 - 6.0f, y0 + mm + 4.0f, x0 + mm + 6.0f, y0 + mm + 6.0f, glm::vec4(0.55f, 0.50f, 0.30f, 0.85f));
    addQuadPx(x0 - 6.0f, y0 - 6.0f, x0 - 4.0f, y0 + mm + 6.0f, glm::vec4(0.55f, 0.50f, 0.30f, 0.85f));
    addQuadPx(x0 + mm + 4.0f, y0 - 6.0f, x0 + mm + 6.0f, y0 + mm + 6.0f, glm::vec4(0.55f, 0.50f, 0.30f, 0.85f));

    // 走廊格子：低处偏冷、高处偏暖，坡道一目了然
    float drop = std::max(0.001f, g_level.statHeightDrop);
    for (int gy = 0; gy < g_level.gh(); ++gy)
    {
        for (int gx = 0; gx < g_level.gw(); ++gx)
        {
            if (g_level.solidCell(gx, gy)) continue;
            float t = std::max(0.0f, std::min(1.0f, -g_level.cellHeight(gx, gy) / drop));

            glm::vec3 warm(0.62f, 0.58f, 0.38f);
            glm::vec3 cold(0.28f, 0.40f, 0.50f);
            glm::vec3 c = warm + (cold - warm) * t;

            glm::vec2 a = worldToPx(g_level.wx(gx), g_level.wz(gy));
            glm::vec2 b = worldToPx(g_level.wx(gx + 1), g_level.wz(gy + 1));
            addQuadPx(a.x + 0.6f, a.y + 0.6f, b.x - 0.6f, b.y - 0.6f, glm::vec4(c, 0.92f));
        }
    }

    // 灯
    for (const Lamp& L : g_level.lamps)
    {
        glm::vec2 p = worldToPx(L.lightPos.x, L.lightPos.z);
        glm::vec4 c;
        if (L.type == 3)      c = glm::vec4(0.95f, 0.20f, 0.15f, 1.0f);
        else if (L.type == 2) c = glm::vec4(0.25f, 0.25f, 0.25f, 0.9f);
        else                  c = glm::vec4(1.0f, 0.92f, 0.45f, 0.95f);
        addQuadPx(p.x - 1.6f, p.y - 1.6f, p.x + 1.6f, p.y + 1.6f, c);
    }

    // 玩家视野扇形 + 朝向箭头
    glm::vec2 pp = worldToPx(g_camera->Position.x, g_camera->Position.z);
    float yawRad = glm::radians(g_camera->Yaw);
    glm::vec2 fwd(std::cos(yawRad), std::sin(yawRad));
    glm::vec2 rgt(-fwd.y, fwd.x);

    const float coneLen = mm * 0.22f;
    for (int k = -2; k <= 2; ++k)
    {
        float a0 = (float)k * 0.24f;
        float a1 = (float)(k + 1) * 0.24f;
        glm::vec2 d0(fwd.x * std::cos(a0) - fwd.y * std::sin(a0), fwd.x * std::sin(a0) + fwd.y * std::cos(a0));
        glm::vec2 d1(fwd.x * std::cos(a1) - fwd.y * std::sin(a1), fwd.x * std::sin(a1) + fwd.y * std::cos(a1));
        glm::vec4 coneColor(1.0f, 0.75f, 0.30f, 0.055f);
        addTriPx(pp, pp + d0 * coneLen, pp + d1 * coneLen, coneColor);
    }

    addTriPx(pp + fwd * 8.0f, pp - fwd * 5.0f + rgt * 5.0f, pp - fwd * 5.0f - rgt * 5.0f,
             glm::vec4(1.0f, 0.45f, 0.15f, 1.0f));

    // 上传并绘制
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    g_overlayShader->use();
    glBindVertexArray(g_overlayVao);
    glBindBuffer(GL_ARRAY_BUFFER, g_overlayVbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(g_overlay.size() * sizeof(OverlayVertex)),
                 g_overlay.data(), GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)g_overlay.size());

    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}

// 全屏后期：暗角 / 颗粒 / 缓慢呼吸
static void drawPost(int fbw, int fbh, float time)
{
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    g_postShader->use();
    glUniform2f(pu_Resolution, (float)fbw, (float)fbh);
    glUniform1f(pu_Time, time);
    glBindVertexArray(g_emptyVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}

// =====================================================================================
//  一帧
// =====================================================================================
static void renderFrame(float time)
{
    int fbw = 0, fbh = 0;
    glfwGetFramebufferSize(g_window, &fbw, &fbh);
    glViewport(0, 0, fbw, fbh);

    glm::vec3 clearCol = toneMapGamma(kFogColor);
    glClearColor(clearCol.r, clearCol.g, clearCol.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    drawScene(time, fbw, fbh);
    drawPost(fbw, fbh, time);
    drawMinimap(fbw, fbh);

    glfwSwapBuffers(g_window);
}

// =====================================================================================
//  随机种子
// =====================================================================================
static uint32_t makeSeed()
{
    std::random_device rd;
    uint64_t t = (uint64_t)std::chrono::high_resolution_clock::now().time_since_epoch().count();
    uint32_t s = (uint32_t)(rd() ^ (uint32_t)t ^ (uint32_t)(t >> 32));
    return s;
}

static void printLevelInfo()
{
    std::cout << "--------------------------------------------------------------------" << std::endl;
    std::cout << "[关卡] 随机种子 seed = " << g_level.seed << std::endl;
    std::cout << "[关卡] 网格 " << g_level.gw() << " x " << g_level.gh()
              << "  (单格 " << g_level.cellSize() << " 米, 关卡 "
              << g_level.worldWidth() << " x " << g_level.worldDepth() << " 米)" << std::endl;
    std::cout << "[关卡] 走廊段数 = " << g_level.statPassages
              << " | 转角 = " << g_level.statTurns
              << " | 分支路口 = " << g_level.statJunctions
              << " | 死胡同 = " << g_level.statDeadEnds << std::endl;
    std::cout << "[关卡] 坡道格子 = " << g_level.statSlopeCells
              << " | 最大落差 = " << g_level.statHeightDrop << " 米"
              << " | 灯 = " << g_level.lamps.size() << " 盏" << std::endl;
    std::cout << "--------------------------------------------------------------------" << std::endl;
}

// =====================================================================================
//  自动巡场截图（--shots）：固定种子，走 6 个机位，各存一张图
// =====================================================================================
namespace
{
    struct Pose
    {
        glm::vec3 pos;      // 眼睛位置
        float yaw;
        float pitch;
        std::string name;
    };

    bool straightRun(const Level& lv, int gx, int gy, int dx, int dz, int steps)
    {
        for (int s = 1; s <= steps; ++s)
            if (lv.solidCell(gx + dx * s, gy + dz * s)) return false;
        return true;
    }

    // 从 (gx,gy) 沿 (dx,dz) 最多能走多少格直路
    int straightLen(const Level& lv, int gx, int gy, int dx, int dz, int maxSteps)
    {
        int n = 0;
        while (n < maxSteps && !lv.solidCell(gx + dx * (n + 1), gy + dz * (n + 1))) ++n;
        return n;
    }

    Pose makePoseAtCell(const Level& lv, int gx, int gy, float yawDeg, float pitchDeg)
    {
        glm::vec3 c = lv.cellCenter(gx, gy);
        Pose p;
        p.pos = glm::vec3(c.x, lv.floorHeightAt(c.x, c.z) + cfg::kEyeHeight, c.z);
        p.yaw = yawDeg;
        p.pitch = pitchDeg;
        return p;
    }

    float yawTo(const glm::vec3& from, const glm::vec3& to)
    {
        return std::atan2(to.z - from.z, to.x - from.x) * 180.0f / cfg::kPi;
    }

    std::vector<Pose> buildShotPoses(const Level& lv)
    {
        std::vector<Pose> poses;
        const int gw = lv.gw(), gh = lv.gh();
        const int dirs[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };

        // ---------- 1. 出生点：望向最长的一条走廊 ----------
        {
            int gx = (int)std::floor((lv.spawnPos.x - lv.wx(0)) / lv.cellSize());
            int gy = (int)std::floor((lv.spawnPos.z - lv.wz(0)) / lv.cellSize());
            gx = std::max(0, std::min(gw - 1, gx));
            gy = std::max(0, std::min(gh - 1, gy));

            int bestD = 0, bestL = -1;
            for (int d = 0; d < 4; ++d)
            {
                int L = straightLen(lv, gx, gy, dirs[d][0], dirs[d][1], 12);
                if (L > bestL) { bestL = L; bestD = d; }
            }
            Pose p = makePoseAtCell(lv, gx, gy, 0.0f, -3.0f);
            p.yaw = std::atan2((float)dirs[bestD][1], (float)dirs[bestD][0]) * 180.0f / cfg::kPi;
            p.name = "01_起始走廊";
            poses.push_back(p);
        }

        // ---------- 2. 荧光灯下的走廊（灯挂在走廊中段，站到 2 格之外正对它）----------
        {
            bool found = false;
            int bestScore = -1, bgx = 0, bgy = 0, bd = 0;

            for (int pass = 0; pass < 2 && !found; ++pass)
            {
                bestScore = -1;
                for (size_t i = 0; i < lv.lamps.size(); ++i)
                {
                    const Lamp& L = lv.lamps[i];
                    if (L.type != (pass == 0 ? 0 : 1)) continue;

                    for (int d = 0; d < 4; ++d)
                    {
                        int len = straightLen(lv, L.gx, L.gy, dirs[d][0], dirs[d][1], 3);
                        if (len < 2) continue;
                        // 灯的后方也要有走廊，画面才不会是"堵死的墙"
                        int behind = straightLen(lv, L.gx, L.gy, -dirs[d][0], -dirs[d][1], 3);
                        int score = len * 2 + behind;
                        if (behind < 1) score -= 3;
                        if (score > bestScore) { bestScore = score; bgx = L.gx; bgy = L.gy; bd = d; }
                    }
                }
                if (bestScore < 0) continue;

                int steps = std::min(2, straightLen(lv, bgx, bgy, dirs[bd][0], dirs[bd][1], 3));
                int sx = bgx + dirs[bd][0] * steps;
                int sy = bgy + dirs[bd][1] * steps;
                Pose p = makePoseAtCell(lv, sx, sy, 0.0f, 12.0f);
                glm::vec3 lampCenter = lv.cellCenter(bgx, bgy);
                lampCenter.y += cfg::kCeilingHeight - 0.10f;
                p.yaw = yawTo(p.pos, lampCenter);
                p.name = "02_荧光灯下";
                poses.push_back(p);
                found = true;
            }
            if (!found)
            {
                Pose p = makePoseAtCell(lv, 1, 1, 0.0f, 0.0f);
                p.name = "02_荧光灯下";
                poses.push_back(p);
            }
        }

        // ---------- 3. 下坡：找高差最大的相邻两格 ----------
        {
            float best = 0.0f;
            int bx = 1, by = 1, ex = 1, ey = 1;
            for (int gy = 1; gy < gh - 1; ++gy)
            {
                for (int gx = 1; gx < gw - 1; ++gx)
                {
                    if (lv.solidCell(gx, gy)) continue;
                    for (int d = 0; d < 4; ++d)
                    {
                        int nx = gx + dirs[d][0], ny = gy + dirs[d][1];
                        if (lv.solidCell(nx, ny)) continue;
                        float dh = lv.cellHeight(gx, gy) - lv.cellHeight(nx, ny);
                        if (dh > best) { best = dh; bx = gx; by = gy; ex = nx; ey = ny; }
                    }
                }
            }
            Pose p = makePoseAtCell(lv, bx, by, 0.0f, -14.0f);
            glm::vec3 c = lv.cellCenter(ex, ey);
            p.yaw = yawTo(p.pos, c);
            p.name = "03_下坡";
            poses.push_back(p);
        }

        // ---------- 4. 岔路口（站在岔路前 2 格，能同时看到左右两条分支）----------
        {
            bool found = false;
            int bestScore = -1, bgx = 0, bgy = 0, bd = 0;
            for (int ny = 0; ny < cfg::kMazeNodesY; ++ny)
            {
                for (int nx = 0; nx < cfg::kMazeNodesX; ++nx)
                {
                    int gx = 2 * nx + 1, gy = 2 * ny + 1;
                    int deg = 0;
                    for (int d = 0; d < 4; ++d)
                        if (!lv.solidCell(gx + dirs[d][0], gy + dirs[d][1])) ++deg;
                    if (deg < 3) continue;

                    for (int d = 0; d < 4; ++d)
                    {
                        int len = straightLen(lv, gx, gy, dirs[d][0], dirs[d][1], 3);
                        if (len < 2) continue;
                        int score = deg * 10 + len;
                        if (score > bestScore) { bestScore = score; bgx = gx; bgy = gy; bd = d; }
                    }
                }
            }
            if (bestScore >= 0)
            {
                int steps = std::min(2, straightLen(lv, bgx, bgy, dirs[bd][0], dirs[bd][1], 3));
                int sx = bgx + dirs[bd][0] * steps;
                int sy = bgy + dirs[bd][1] * steps;
                Pose p = makePoseAtCell(lv, sx, sy, 0.0f, -4.0f);
                glm::vec3 jc = lv.cellCenter(bgx, bgy);
                p.yaw = yawTo(p.pos, glm::vec3(jc.x, p.pos.y, jc.z));
                p.name = "04_岔路口";
                poses.push_back(p);
                found = true;
            }
            if (!found)
            {
                Pose p = makePoseAtCell(lv, 1, 1, 0.0f, 0.0f);
                p.name = "04_岔路口";
                poses.push_back(p);
            }
        }

        // ---------- 5. 应急红灯（找红灯，退后 2~3 格正对它）----------
        {
            bool found = false;
            for (size_t i = 0; i < lv.lamps.size() && !found; ++i)
            {
                const Lamp& L = lv.lamps[i];
                if (L.type != 3) continue;
                for (int steps = 3; steps >= 1 && !found; --steps)
                {
                    for (int d = 0; d < 4 && !found; ++d)
                    {
                        if (!straightRun(lv, L.gx, L.gy, dirs[d][0], dirs[d][1], steps)) continue;
                        int sx = L.gx + dirs[d][0] * steps, sy = L.gy + dirs[d][1] * steps;
                        Pose p = makePoseAtCell(lv, sx, sy, 0.0f, 4.0f);
                        p.yaw = yawTo(p.pos, L.panelCenter);
                        p.name = "05_应急红灯";
                        poses.push_back(p);
                        found = true;
                    }
                }
            }
            if (!found)
            {
                Pose p = makePoseAtCell(lv, gw / 2, gh / 2, 0.0f, 0.0f);
                p.name = "05_应急红灯";
                poses.push_back(p);
            }
        }

        // ---------- 6. 湿地上的脚印（站到足迹起点后方，低头看）----------
        {
            glm::vec3 s = lv.trailStart;
            glm::vec3 dvec = lv.trailDir;
            glm::vec3 eye = s - dvec * 1.6f;
            if (lv.solidAtWorld(eye.x, eye.z)) eye = s;

            Pose p;
            p.pos = glm::vec3(eye.x, lv.floorHeightAt(eye.x, eye.z) + cfg::kEyeHeight, eye.z);
            p.yaw = std::atan2(dvec.z, dvec.x) * 180.0f / cfg::kPi;
            p.pitch = -24.0f;
            p.name = "06_湿脚印";
            poses.push_back(p);
        }

        // ---------- 7. 最长的一条走廊（走廊尽头消失在雾里）----------
        {
            int bestLen = 0, bgx = 1, bgy = 1, bd = 0;
            for (int gy = 1; gy < gh - 1; ++gy)
            {
                for (int gx = 1; gx < gw - 1; ++gx)
                {
                    if (lv.solidCell(gx, gy)) continue;
                    for (int d = 0; d < 4; ++d)
                    {
                        int len = straightLen(lv, gx, gy, dirs[d][0], dirs[d][1], 10);
                        if (len > bestLen) { bestLen = len; bgx = gx; bgy = gy; bd = d; }
                    }
                }
            }
            if (bestLen >= 3)
            {
                Pose p = makePoseAtCell(lv, bgx, bgy, 0.0f, -2.0f);
                p.yaw = std::atan2((float)dirs[bd][1], (float)dirs[bd][0]) * 180.0f / cfg::kPi;
                p.name = "07_长走廊";
                poses.push_back(p);
            }
        }

        return poses;
    }
}

static int runShotMode(uint32_t seed)
{
    std::cout << "[巡场] 使用固定种子 " << seed << " 生成关卡..." << std::endl;
    g_level.generate(seed);
    g_level.buildStaticMeshes();
    g_level.buildPanelMesh();
    printLevelInfo();

    std::vector<Pose> poses = buildShotPoses(g_level);
    if (poses.size() < 6)
    {
        std::cout << "[巡场] 机位不足 6 个，退出" << std::endl;
        return 1;
    }

    // 先把灯光状态推进 3 秒，让闪烁灯进入随机相位
    float simTime = 3.0f;
    g_level.updateLights(simTime, 1.0f / 60.0f, false);

    std::ofstream manifest(g_shotDir + "poses.txt");
    manifest << "seed = " << seed << "\n";
    manifest << "passages = " << g_level.statPassages
             << ", turns = " << g_level.statTurns
             << ", junctions = " << g_level.statJunctions
             << ", deadEnds = " << g_level.statDeadEnds
             << ", slopeCells = " << g_level.statSlopeCells
             << ", drop = " << g_level.statHeightDrop << " m"
             << ", lamps = " << g_level.lamps.size() << "\n";

    for (size_t i = 0; i < poses.size(); ++i)
    {
        const Pose& p = poses[i];
        g_camera->Position = p.pos;
        g_camera->Yaw = p.yaw;
        g_camera->Pitch = p.pitch;
        g_camera->ProcessMouseMovement(0.0f, 0.0f);   // 触发朝向向量更新

        // 若站在闪灯旁，等到灯亮的瞬间再拍
        for (int k = 0; k < 90; ++k)
        {
            simTime += 1.0f / 30.0f;
            g_level.updateLights(simTime, 1.0f / 30.0f, false);
            bool bright = true;
            for (const Lamp& L : g_level.lamps)
            {
                if (L.type != 1) continue;
                if (glm::length(L.panelCenter - p.pos) > 12.0f) continue;
                if (L.intensity < L.baseIntensity * 0.75f) { bright = false; break; }
            }
            if (bright && k >= 20) break;
        }

        // 跳帧渲染，让 mipmap/驱动稳定
        for (int k = 0; k < 4; ++k) renderFrame(simTime);
        glFinish();

        char path[256];
        snprintf(path, sizeof(path), "%sshot_%d.bmp", g_shotDir.c_str(), (int)i + 1);
        captureScreenshot(path);

        char line[512];
        snprintf(line, sizeof(line), "%s : pos(%.2f, %.2f, %.2f) yaw %.1f pitch %.1f\n",
                 p.name.c_str(), p.pos.x, p.pos.y, p.pos.z, p.yaw, p.pitch);
        manifest << line;
        std::cout << "[巡场] " << line;
    }
    manifest.close();

    std::cout << "[巡场] 完成，截图输出到 " << g_shotDir << std::endl;
    return 0;
}

// =====================================================================================
//  自检模式（--selftest）：验证连通性 / 碰撞 / 高度约束 / 渲染性能
// =====================================================================================
static int runSelfTest(uint32_t seed)
{
    int fails = 0;

    std::cout << "[自检] 重新生成关卡 seed = " << seed << std::endl;
    g_level.generate(seed);
    g_level.buildStaticMeshes();
    g_level.buildPanelMesh();
    printLevelInfo();

    const int gw = g_level.gw(), gh = g_level.gh();
    const float cell = g_level.cellSize();

    auto cellOf = [&](float wx, float wz, int& gx, int& gy)
    {
        gx = (int)std::floor((wx - g_level.wx(0)) / cell);
        gy = (int)std::floor((wz - g_level.wz(0)) / cell);
    };

    // ---------- 1. 连通性：从出生格开始洪泛 ----------
    int totalOpen = 0;
    for (int gy = 0; gy < gh; ++gy)
        for (int gx = 0; gx < gw; ++gx)
            if (!g_level.solidCell(gx, gy)) ++totalOpen;

    int sgx = 0, sgy = 0;
    cellOf(g_level.spawnPos.x, g_level.spawnPos.z, sgx, sgy);
    std::vector<int> dist((size_t)gw * gh, -1);
    std::vector<int> q;
    int start = sgy * gw + sgx;
    dist[(size_t)start] = 0;
    q.push_back(start);
    const int dirs[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    for (size_t head = 0; head < q.size(); ++head)
    {
        int cur = q[head];
        int cx = cur % gw, cy = cur / gw;
        for (int d = 0; d < 4; ++d)
        {
            int nx = cx + dirs[d][0], ny = cy + dirs[d][1];
            if (nx < 0 || nx >= gw || ny < 0 || ny >= gh) continue;
            int ni = ny * gw + nx;
            if (dist[(size_t)ni] != -1) continue;
            if (g_level.solidCell(nx, ny)) continue;
            dist[(size_t)ni] = dist[(size_t)cur] + 1;
            q.push_back(ni);
        }
    }
    int reached = (int)q.size();
    std::cout << "[自检 1] 连通性：可达 " << reached << " / " << totalOpen << " 个走廊格子 -> "
              << (reached == totalOpen ? "PASS" : "FAIL") << std::endl;
    if (reached != totalOpen) ++fails;

    // ---------- 2. 寻路行走：沿 BFS 路径真实走一遍，检查碰撞 / 高度 / 是否进入几何体 ----------
    auto bfsPath = [&](int from, int to) -> std::vector<int>
    {
        std::vector<int> prev((size_t)gw * gh, -2);
        std::vector<int> qq;
        prev[(size_t)from] = -1;
        qq.push_back(from);
        for (size_t head = 0; head < qq.size() && prev[(size_t)to] == -2; ++head)
        {
            int cur = qq[head];
            int cx = cur % gw, cy = cur / gw;
            for (int d = 0; d < 4; ++d)
            {
                int nx = cx + dirs[d][0], ny = cy + dirs[d][1];
                if (nx < 0 || nx >= gw || ny < 0 || ny >= gh) continue;
                int ni = ny * gw + nx;
                if (prev[(size_t)ni] != -2 || g_level.solidCell(nx, ny)) continue;
                prev[(size_t)ni] = cur;
                qq.push_back(ni);
            }
        }
        std::vector<int> path;
        if (prev[(size_t)to] == -2) return path;
        for (int cur = to; cur != -1; cur = prev[(size_t)cur]) path.push_back(cur);
        std::reverse(path.begin(), path.end());
        return path;
    };

    Camera cam(g_level.spawnPos, glm::vec3(0.0f, 1.0f, 0.0f), g_level.spawnYaw, 0.0f);
    const float r = cfg::kPlayerRadius;
    const float dt = 1.0f / 60.0f;
    const float speed = 2.3f;
    int violations = 0, blockedFrames = 0, walks = 0;
    float walked = 0.0f;
    std::vector<unsigned char> visited((size_t)gw * gh, 0);
    std::mt19937 walkRng(seed ^ 0x9e3779b9u);

    for (int w = 0; w < 20; ++w)
    {
        int target = (int)(walkRng() % (uint32_t)(gw * gh));
        for (int attempt = 0; attempt < 200 && g_level.solidCell(target % gw, target / gw); ++attempt)
            target = (int)(walkRng() % (uint32_t)(gw * gh));

        int cgx = 0, cgy = 0;
        cellOf(cam.Position.x, cam.Position.z, cgx, cgy);
        std::vector<int> path = bfsPath(cgy * gw + cgx, target);
        if (path.size() < 2) continue;
        ++walks;

        for (size_t k = 1; k < path.size(); ++k)
        {
            int cx = path[k] % gw, cy = path[k] / gw;
            glm::vec3 wp = g_level.cellCenter(cx, cy);
            for (int step = 0; step < 240; ++step)     // 每个途径格最多 4 秒
            {
                glm::vec3 p = cam.Position;
                float dx = wp.x - p.x, dz = wp.z - p.z;
                float len = std::sqrt(dx * dx + dz * dz);
                if (len < 0.05f) break;
                dx /= len; dz /= len;

                float nx = p.x + dx * speed * dt;
                float nz = p.z + dz * speed * dt;
                float ox = p.x, oz = p.z;
                if (g_level.canStand(nx, p.z, r)) p.x = nx;
                if (g_level.canStand(p.x, nz, r)) p.z = nz;
                if (std::fabs(p.x - ox) < 1e-6f && std::fabs(p.z - oz) < 1e-6f) ++blockedFrames;

                walked += std::sqrt((p.x - ox) * (p.x - ox) + (p.z - oz) * (p.z - oz));
                float ground = g_level.floorHeightAt(p.x, p.z);
                p.y = ground + cfg::kEyeHeight;
                cam.Position = p;

                // 约束检查
                if (g_level.solidAtWorld(p.x, p.z)) ++violations;
                if (p.y - ground < 1.0f || p.y - ground > cfg::kCeilingHeight - 0.05f) ++violations;

                int gx = 0, gy = 0;
                cellOf(p.x, p.z, gx, gy);
                if (gx >= 0 && gx < gw && gy >= 0 && gy < gh) visited[(size_t)gy * gw + gx] = 1;
            }
        }
    }

    int visitedCount = 0;
    for (unsigned char v : visited) visitedCount += (v ? 1 : 0);

    std::cout << "[自检 2] 沿 " << walks << " 条 BFS 路径行走 " << walked << " 米，经过 " << visitedCount
              << " / " << totalOpen << " 个格子，卡住 " << blockedFrames << " 帧，越界/穿墙违规 "
              << violations << " 次 -> " << (violations == 0 ? "PASS" : "FAIL") << std::endl;
    if (violations != 0) ++fails;
    if (visitedCount < totalOpen / 2) { std::cout << "[自检 2] 覆盖不足 -> FAIL" << std::endl; ++fails; }
    // ---------- 3. 渲染性能 ----------
    float simTime = 0.0f;
    for (int i = 0; i < 10; ++i) { g_level.updateLights(simTime, dt, false); simTime += dt; renderFrame(simTime); }
    glFinish();

    const int benchFrames = 240;
    double t0 = glfwGetTime();
    for (int i = 0; i < benchFrames; ++i)
    {
        simTime += dt;
        g_level.updateLights(simTime, dt, false);
        renderFrame(simTime);
    }
    glFinish();
    double elapsed = glfwGetTime() - t0;
    double fps = benchFrames / std::max(elapsed, 1e-6);

    std::cout << "[自检 3] 渲染 " << benchFrames << " 帧耗时 " << elapsed << " 秒 -> 平均 "
              << fps << " FPS -> " << (fps > 30.0 ? "PASS" : "FAIL") << std::endl;
    if (fps <= 30.0) ++fails;

    // ---------- 4. 灯光 ----------
    int lit = 0;
    for (const Lamp& L : g_level.lamps)
        if (L.type != 2 && L.intensity > 0.01f) ++lit;
    std::cout << "[自检 4] 点光源数量 " << lit << "（要求 >= 2）-> " << (lit >= 2 ? "PASS" : "FAIL") << std::endl;
    if (lit < 2) ++fails;

    std::cout << "\n[自检] 总计 " << (fails == 0 ? "全部通过" : "存在失败项") << std::endl;
    return fails == 0 ? 0 : 1;
}

// =====================================================================================
//  入口
// =====================================================================================
int main(int argc, char** argv)
{
    SetConsoleOutputCP(65001);      // 控制台按 UTF-8 输出中文

    bool shotMode = false;
    bool selfTest = false;
    uint32_t fixedSeed = 0;
    bool hasSeed = false;

    for (int i = 1; i < argc; ++i)
    {
        std::string a = argv[i];
        if (a == "--shots") shotMode = true;
        else if (a == "--selftest") selfTest = true;
        else if (a == "--seed" && i + 1 < argc) { fixedSeed = (uint32_t)std::strtoul(argv[++i], nullptr, 10); hasSeed = true; }
    }

    // ---- 着色器目录 ----
    {
        std::vector<std::string> cands = { "shaders/", "../shaders/", "../../shaders/", "../../../shaders/" };
        try
        {
            std::filesystem::path exeDir = std::filesystem::absolute(argv[0]).parent_path();
            cands.push_back((exeDir / "shaders").string() + "/");
            cands.push_back((exeDir / "../../shaders").string() + "/");
        }
        catch (...) {}
        for (const std::string& c : cands)
            if (fileExists(c + "scene.vert")) { g_shaderDir = c; break; }
    }
    std::cout << "[初始化] 着色器目录: " << g_shaderDir << std::endl;

    // ---- 截图目录 ----
    try { std::filesystem::create_directories("screenshots"); } catch (...) {}
    try { std::filesystem::create_directories("docs"); } catch (...) {}

    // ---- 窗口 ----
    glfwSetErrorCallback([](int code, const char* desc) {
        std::cout << "[GLFW 错误] " << code << " : " << (desc ? desc : "") << std::endl;
    });

    if (!glfwInit())
    {
        std::cout << "[错误] GLFW 初始化失败" << std::endl;
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);

    const int winW = 1280, winH = 720;
    g_window = glfwCreateWindow(winW, winH, "Backrooms | 正在初始化...", nullptr, nullptr);
    if (!g_window)
    {
        std::cout << "[错误] 无法创建 GLFW 窗口（可能不支持 OpenGL 3.3）" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(g_window);
    glfwSetFramebufferSizeCallback(g_window, framebufferSizeCallback);
    glfwSetCursorPosCallback(g_window, mouseCallback);
    glfwSetScrollCallback(g_window, scrollCallback);
    glfwSetKeyCallback(g_window, keyCallback);
    glfwSwapInterval((shotMode || selfTest) ? 0 : 1);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cout << "[错误] GLAD 初始化失败" << std::endl;
        glfwTerminate();
        return -1;
    }

    std::cout << "[OpenGL] " << (const char*)glGetString(GL_VERSION) << std::endl;
    std::cout << "[显卡]   " << (const char*)glGetString(GL_RENDERER) << std::endl;

    // ---- 关卡 ----
    uint32_t seed = hasSeed ? fixedSeed : (shotMode ? 20261128u : makeSeed());
    g_level.generate(seed);
    g_level.buildStaticMeshes();
    g_level.buildPanelMesh();

    g_camera = new Camera(g_level.spawnPos, glm::vec3(0.0f, 1.0f, 0.0f), g_level.spawnYaw, 0.0f);
    g_camera->MovementSpeed = g_moveSpeed;

    initGlResources();
    printLevelInfo();

    if (selfTest)
    {
        int rc = runSelfTest(hasSeed ? fixedSeed : 20261128u);
        glfwDestroyWindow(g_window);
        glfwTerminate();
        return rc;
    }

    if (shotMode)
    {
        int rc = runShotMode(seed);
        glfwDestroyWindow(g_window);
        glfwTerminate();
        return rc;
    }

    // ---- 交互模式 ----
    glfwSetInputMode(g_window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    if (glfwRawMouseMotionSupported())
        glfwSetInputMode(g_window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);

    std::cout << "\n=================  操作说明  =================" << std::endl;
    std::cout << "  W/A/S/D  移动        Shift  加速" << std::endl;
    std::cout << "  鼠标      转动视角     ESC    退出" << std::endl;
    std::cout << "  F12  截图            F      减弱灯光闪烁" << std::endl;
    std::cout << "  R    重新生成关卡     M      开关小地图" << std::endl;
    std::cout << "==============================================\n" << std::endl;

    double lastTime = glfwGetTime();
    float  simTime = 0.0f;

    while (!glfwWindowShouldClose(g_window))
    {
        double now = glfwGetTime();
        float dt = (float)(now - lastTime);
        lastTime = now;
        if (dt > 0.1f) dt = 0.1f;
        simTime += dt;

        // ---- 输入 ----
        bool walking = false;
        glm::vec3 forward(std::cos(glm::radians(g_camera->Yaw)), 0.0f, std::sin(glm::radians(g_camera->Yaw)));
        glm::vec3 right(-forward.z, 0.0f, forward.x);
        glm::vec3 move(0.0f);

        if (glfwGetKey(g_window, GLFW_KEY_W) == GLFW_PRESS) move += forward;
        if (glfwGetKey(g_window, GLFW_KEY_S) == GLFW_PRESS) move -= forward;
        if (glfwGetKey(g_window, GLFW_KEY_D) == GLFW_PRESS) move += right;
        if (glfwGetKey(g_window, GLFW_KEY_A) == GLFW_PRESS) move -= right;

        if (glm::length(move) > 0.0001f)
        {
            move = glm::normalize(move);
            float speed = g_moveSpeed;
            if (glfwGetKey(g_window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
                glfwGetKey(g_window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS) speed *= 1.85f;
            moveWithCollision(move * speed * dt);
            walking = true;
            g_walkPhase += dt * speed * 2.6f;
        }

        updateCamera(dt, walking);
        g_level.updateLights(simTime, dt, g_reduceFlicker);

        // ---- 重新生成 ----
        if (g_regenerate)
        {
            g_regenerate = false;
            g_level.destroyGl();
            uint32_t s = makeSeed();
            g_level.generate(s);
            g_level.buildStaticMeshes();
            g_level.buildPanelMesh();
            g_camera->Position = g_level.spawnPos;
            g_camera->Yaw = g_level.spawnYaw;
            g_camera->Pitch = 0.0f;
            printLevelInfo();
        }

        // ---- 渲染 ----
        renderFrame(simTime);

        // ---- 自动截图 ----
        if (g_screenshotRequest)
        {
            g_screenshotRequest = false;
            char path[256];
            snprintf(path, sizeof(path), "%sshot_%lld.bmp", g_shotDir.c_str(),
                     (long long)std::chrono::duration_cast<std::chrono::seconds>(
                         std::chrono::system_clock::now().time_since_epoch()).count());
            captureScreenshot(path);
        }

        // ---- 标题栏：FPS + 相机坐标（周期刷新）----
        g_frameCount++;
        g_titleTimer += dt;
        if (g_titleTimer >= 0.25f)
        {
            g_fpsShown = (float)g_frameCount / g_titleTimer;
            char title[256];
            snprintf(title, sizeof(title),
                     "Backrooms Lab | FPS %.0f | Camera (x=%.2f, y=%.2f, z=%.2f)",
                     g_fpsShown,
                     g_camera->Position.x, g_camera->Position.y, g_camera->Position.z);
            glfwSetWindowTitle(g_window, title);
            g_frameCount = 0;
            g_titleTimer = 0.0f;
        }

        glfwPollEvents();
    }

    delete g_camera;
    delete g_sceneShader;
    delete g_decalShader;
    delete g_overlayShader;
    delete g_postShader;
    g_level.destroyGl();

    glfwDestroyWindow(g_window);
    glfwTerminate();
    return 0;
}
