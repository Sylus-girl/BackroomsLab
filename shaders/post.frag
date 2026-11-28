#version 330 core
// =====================================================================
//  post.frag —— 后期叠加：暗角 + 极轻的胶片颗粒 + 缓慢“呼吸”
//  全部以“压暗”的方式实现（alpha 混合黑），不会出现全屏强闪
// =====================================================================
in vec2 vUV;
out vec4 FragColor;

uniform vec2  uResolution;
uniform float uTime;

float hash12(vec2 p)
{
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

void main()
{
    vec2 d = vUV - vec2(0.5);
    d.x *= uResolution.x / max(uResolution.y, 1.0);

    float r = length(d);

    // 暗角
    float vig = smoothstep(1.05, 0.32, r);
    float dark = (1.0 - vig) * 0.55;

    // 胶片颗粒
    float g = hash12(gl_FragCoord.xy + uTime * 71.0);
    dark += max(g - 0.5, 0.0) * 0.07;

    // 画面底部稍沉，加强“看不到头”的压迫感
    dark += (1.0 - smoothstep(0.0, 0.26, vUV.y)) * 0.10;

    // 极缓慢的呼吸
    dark += 0.02 * (0.5 + 0.5 * sin(uTime * 0.7));

    FragColor = vec4(0.0, 0.0, 0.0, clamp(dark, 0.0, 0.92));
}
