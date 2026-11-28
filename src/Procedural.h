// =====================================================================================
//  Procedural.h  ——  程序化纹理生成（全部由算法在运行时生成，不使用任何外部图片文件）
// =====================================================================================
#ifndef PROCEDURAL_H
#define PROCEDURAL_H

#include "Common.h"

namespace proc
{
    // 以下函数返回 size*size*4 的 RGBA8 像素数据（行优先，第 0 行对应纹理 v=0）
    std::vector<unsigned char> wallpaper(int size);    // 发黄的旧墙纸 + 霉斑 + 竖向流痕
    std::vector<unsigned char> carpet(int size);       // 潮湿的旧地毯
    std::vector<unsigned char> ceilingTile(int size);  // 矿棉吸音板 + 水渍
    std::vector<unsigned char> lampPanel(int size);    // 荧光灯灯罩亮斑
    std::vector<unsigned char> footprint(int size);    // 半个脚印（带 alpha 的道具贴花）

    // 上传为 GL 纹理（自动生成 mipmap / 各向异性过滤）
    GLuint upload(const std::vector<unsigned char>& rgba, int size, bool repeat = true);
}

#endif // PROCEDURAL_H
