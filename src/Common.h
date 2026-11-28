// =====================================================================================
//  Common.h  ——  公共头文件 / 全局常量
//  计算机图形图像处理上机：基于 OpenGL 3.3 Core 的第一人称“后室(Backrooms)”低恐场景
// =====================================================================================
#ifndef COMMON_H
#define COMMON_H

// 必须先包含 glad，且告诉 GLFW 不要再去包含系统自带的 GL 头文件
#define GLFW_INCLUDE_NONE
#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace cfg
{
    // ---- 迷宫尺寸（逻辑节点数）----
    // 网格 = (2*节点数 + 1) 个格子，奇数格是“房间/路口”，偶数格是“墙/通道”
    constexpr int   kMazeNodesX = 9;
    constexpr int   kMazeNodesY = 9;
    constexpr int   kGridW = kMazeNodesX * 2 + 1;      // 19
    constexpr int   kGridH = kMazeNodesY * 2 + 1;      // 19

    constexpr float kCellSize      = 2.2f;    // 单个网格边长(米)
    constexpr float kCeilingHeight = 2.80f;   // 层高(米)
    constexpr float kEyeHeight     = 1.55f;   // 眼睛离地高度(米)
    constexpr float kPlayerRadius  = 0.28f;   // 玩家碰撞半径(米)

    constexpr float kFogDensity    = 0.072f;  // 指数雾密度
    constexpr int   kMaxLights     = 16;      // 着色器同时处理的点光源上限

    constexpr float kPi = 3.14159265358979f;

    // ---- 材质编号（与 scene.frag 中的 uMaterial 对应）----
    constexpr int kMatWall    = 0;
    constexpr int kMatFloor   = 1;
    constexpr int kMatCeiling = 2;
    constexpr int kMatLamp    = 3;
}

#endif // COMMON_H
