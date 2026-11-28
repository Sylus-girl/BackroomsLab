#version 330 core
// =====================================================================
//  scene.vert —— 场景几何顶点着色器（世界坐标 -> 裁剪空间）
// =====================================================================
layout (location = 0) in vec3  aPos;
layout (location = 1) in vec3  aNormal;
layout (location = 2) in vec2  aUV;
layout (location = 3) in float aAO;

uniform mat4 uViewProj;
uniform mat4 uModel;      // 静态几何传单位矩阵；灯板传各自的模型矩阵

out vec3  vWorldPos;
out vec3  vNormal;
out vec2  vUV;
out float vAO;

void main()
{
    vec4 world = uModel * vec4(aPos, 1.0);
    vWorldPos  = world.xyz;
    vNormal    = mat3(uModel) * aNormal;
    vUV        = aUV;
    vAO        = aAO;

    gl_Position = uViewProj * world;
}
