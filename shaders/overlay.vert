#version 330 core
// =====================================================================
//  overlay.vert —— 2D 叠加层（小地图），顶点直接使用 NDC 坐标
// =====================================================================
layout (location = 0) in vec2 aPos;
layout (location = 1) in vec4 aColor;

out vec4 vColor;

void main()
{
    vColor = aColor;
    gl_Position = vec4(aPos, 0.0, 1.0);
}
