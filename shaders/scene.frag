#version 330 core
in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;

out vec4 FragColor;

// 材质：0 墙 / 1 地板 / 2 天花板 / 3 荧光灯 / 4 剪影
uniform int uMaterial;

uniform sampler2D uWallTex;
uniform sampler2D uFloorTex;
uniform sampler2D uCeilTex;
uniform sampler2D uLampTex;

uniform vec3  uViewPos;
uniform vec3  uFogColor;
uniform float uFogStart;
uniform float uFogEnd;

uniform int   uLightCount;
uniform vec3  uLightPos[8];
uniform vec3  uLightColor[8];
uniform float uLightIntensity[8];

uniform float uAmbient;

void main()
{
    vec3 normal = normalize(vNormal);
    vec3 albedo = vec3(0.5);

    if (uMaterial == 0)       albedo = texture(uWallTex,  vUV).rgb;
    else if (uMaterial == 1)  albedo = texture(uFloorTex, vUV).rgb;
    else if (uMaterial == 2)  albedo = texture(uCeilTex,  vUV).rgb;
    else if (uMaterial == 3)  albedo = texture(uLampTex,  vUV).rgb;
    else                      albedo = vec3(0.010, 0.010, 0.012);

    vec3 color;

    if (uMaterial == 3)
    {
        // 荧光灯面板：自发光，亮度略高于墙面，产生过曝的黄白光斑
        color = albedo * 1.15;
    }
    else if (uMaterial == 4)
    {
        // 远处剪影：几乎全黑，只保留一点点环境光轮廓
        color = albedo + albedo * 0.0;
    }
    else
    {
        // 环境光（很弱的黄色底光）；天花板额外补一点，避免大面积纯黑
        float ambient = (uMaterial == 2) ? uAmbient * 3.2 : uAmbient;
        color = albedo * ambient;

        // 多个点光源，按距离平方衰减
        for (int i = 0; i < uLightCount; i++)
        {
            vec3  toLight = uLightPos[i] - vWorldPos;
            float d = length(toLight);
            vec3  L = toLight / max(d, 0.001);

            float ndl = max(dot(normal, L), 0.0);
            float atten = 1.0 / (1.0 + 0.42 * d + 0.065 * d * d);

            color += albedo * uLightColor[i] * uLightIntensity[i] * ndl * atten;
        }
    }

    // 线性雾：与清屏色一致，让走廊尽头自然"消失"在黄雾里
    float dist = length(uViewPos - vWorldPos);
    float fog = clamp((dist - uFogStart) / (uFogEnd - uFogStart), 0.0, 1.0);

    color = mix(color, uFogColor, fog);

    FragColor = vec4(color, 1.0);
}
