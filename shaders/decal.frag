#version 330 core
// =====================================================================
//  decal.frag —— 半透明贴花（湿脚印），同样受雾影响
// =====================================================================
in vec2 vUV;
in vec3 vWorldPos;
out vec4 FragColor;

uniform sampler2D uTex;
uniform vec4  uColor;
uniform vec3  uCameraPos;
uniform vec3  uFogColor;
uniform float uFogDensity;

void main()
{
    vec4 texel = texture(uTex, vUV);
    float alpha = texel.a * uColor.a;
    if (alpha < 0.004) discard;

    float dist = length(uCameraPos - vWorldPos);
    float fog = 1.0 - exp(-pow(dist * uFogDensity, 2.0));

    vec3 c = mix(texel.rgb * uColor.rgb, uFogColor, fog);
    FragColor = vec4(c, alpha * (1.0 - fog * 0.9));
}
