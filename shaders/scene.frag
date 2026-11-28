#version 330 core
// =====================================================================
//  scene.frag —— 场景片元着色器
//     · 程序化纹理采样 + 片元级污渍细节
//     · 多点点光源（距离衰减）+ 预烘焙 AO
//     · 指数雾 / 曝光 / Reinhard 色调映射 / gamma
// =====================================================================
in vec3  vWorldPos;
in vec3  vNormal;
in vec2  vUV;
in float vAO;

out vec4 FragColor;

uniform sampler2D uTex;
uniform vec3  uCameraPos;

uniform int   uNumLights;
uniform vec3  uLightPos[16];
uniform vec3  uLightColor[16];      // 已乘上当前亮度

uniform int   uMaterial;            // 0 墙 1 地 2 顶 3 灯板
uniform vec3  uEmissiveColor;

uniform vec3  uFogColor;
uniform vec3  uAmbient;
uniform float uFogDensity;
uniform float uExposure;
uniform float uTime;

// ---------------- 片元级噪声（污渍 / 颗粒） ----------------
float hash12(vec2 p)
{
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

float vnoise2(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash12(i);
    float b = hash12(i + vec2(1.0, 0.0));
    float c = hash12(i + vec2(0.0, 1.0));
    float d = hash12(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm2(vec2 p)
{
    float s = 0.0;
    float amp = 0.5;
    for (int i = 0; i < 4; ++i)
    {
        s += amp * vnoise2(p);
        p *= 2.03;
        amp *= 0.5;
    }
    return s;
}

void main()
{
    vec3 N = normalize(vNormal);
    vec3 albedo = texture(uTex, vUV).rgb;
    vec3 color;

    if (uMaterial == 3)
    {
        // ---------- 灯板：自发光 ----------
        color = albedo * uEmissiveColor;
    }
    else
    {
        // ---------- 程序化污渍：墙面是竖向流痕，地面/天花是平面斑块 ----------
        vec2 stainUV;
        if (uMaterial == 1 || uMaterial == 2)
            stainUV = vWorldPos.xz * 0.33;
        else
            stainUV = vec2((vWorldPos.x + vWorldPos.z) * 0.45, vWorldPos.y * 0.75);

        float st = fbm2(stainUV + 3.7);
        float stain = smoothstep(0.52, 0.80, st);
        albedo = mix(albedo, albedo * vec3(0.42, 0.40, 0.32), stain * 0.55);

        // 墙脚一圈脏污（vUV.y = 离地高度 / 层高）
        if (uMaterial == 0)
        {
            float dirt = smoothstep(0.22, 0.0, vUV.y) * 0.35;
            albedo *= (1.0 - dirt);
        }

        // 细颗粒
        float grain = hash12(vWorldPos.xz * 121.0 + vWorldPos.y * 63.0);
        albedo *= 0.955 + 0.09 * grain;

        // ---------- 点光源 ----------
        vec3 V = normalize(uCameraPos - vWorldPos);
        vec3 diffuse = vec3(0.0);
        vec3 spec    = vec3(0.0);
        float shininess   = (uMaterial == 1) ? 26.0 : 14.0;
        float specScale   = (uMaterial == 1) ? 0.12 : 0.05;

        for (int i = 0; i < uNumLights; ++i)
        {
            vec3  toL   = uLightPos[i] - vWorldPos;
            float dist2 = max(dot(toL, toL), 0.0001);
            float dist  = sqrt(dist2);
            vec3  L     = toL / dist;

            float atten = 1.0 / (1.0 + 0.22 * dist + 0.22 * dist2);
            float ndl   = max(dot(N, L), 0.0);
            float wrap  = ndl * 0.82 + 0.18 * max(dot(N, L) * 0.5 + 0.5, 0.0);

            diffuse += uLightColor[i] * atten * wrap;

            vec3 H = normalize(L + V);
            spec += uLightColor[i] * atten * pow(max(dot(N, H), 0.0), shininess) * specScale;
        }

        color = albedo * (uAmbient + diffuse) * vAO + spec * vAO;
    }

    // ---------- 指数雾 ----------
    float camDist = length(uCameraPos - vWorldPos);
    float fog = 1.0 - exp(-pow(camDist * uFogDensity, 2.0));
    color = mix(color, uFogColor, clamp(fog, 0.0, 1.0));

    // ---------- 曝光 / 色调映射 / gamma ----------
    color *= uExposure;
    color = color / (color + vec3(1.0));
    color = pow(color, vec3(1.0 / 2.2));

    // 轻微抖动，消除暗部渐变的 8bit 色带
    float dither = (hash12(gl_FragCoord.xy + vec2(37.0, 17.0)) - 0.5) / 255.0;
    color += vec3(dither);

    FragColor = vec4(color, 1.0);
}
