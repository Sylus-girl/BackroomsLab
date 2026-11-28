#version 330 core
// =====================================================================
//  overlay.frag —— 2D 叠加层片元着色器（顶点色 + alpha 混合）
// =====================================================================
in vec4 vColor;
out vec4 FragColor;

void main()
{
    FragColor = vColor;
}
