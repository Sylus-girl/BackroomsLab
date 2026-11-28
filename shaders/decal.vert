#version 330 core
// =====================================================================
//  decal.vert —— 地面贴花（脚印）顶点着色器
// =====================================================================
layout (location = 0) in vec3 aPos;
layout (location = 2) in vec2 aUV;

uniform mat4 uViewProj;

out vec2 vUV;
out vec3 vWorldPos;

void main()
{
    vUV       = aUV;
    vWorldPos = aPos;
    gl_Position = uViewProj * vec4(aPos, 1.0);
}
