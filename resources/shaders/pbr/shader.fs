#version 330 core
in vec3 worldPosition;
in vec3 worldNormal;
in vec3 worldTangent;
in vec2 uv;
out vec4 fragColor;

uniform vec3 eyePosition;
uniform vec3 lightPosition[2];
uniform vec3 lightIntensity[2];
uniform bool textured;
uniform bool normalMapping;
uniform float metallic;
uniform float roughness;
uniform sampler2D albedoMap, normalMap, metallicMap, roughnessMap, aoMap;

const float PI = 3.14159265;

float distributionGGX(float nDotH, float rough) {
    float alpha = rough * rough;
    float alpha2 = alpha * alpha;
    float denom = nDotH * nDotH * (alpha2 - 1.0) + 1.0;
    return alpha2 / (PI * denom * denom);
}

float geometrySchlick(float nDotX, float rough) {
    float k = (rough + 1.0) * (rough + 1.0) / 8.0;
    return nDotX / (nDotX * (1.0 - k) + k);
}

void main() {
    vec3 n = normalize(worldNormal);
    if (textured && normalMapping) {
        vec3 t = normalize(worldTangent - n * dot(worldTangent, n));
        vec3 b = cross(t, n);
        n = normalize(mat3(t, b, n) * (texture(normalMap, uv).rgb * 2.0 - 1.0));
    }

    // 只有基础色贴图由 sRGB 纹理自动解码；其余通道按线性数据采样。
    vec3 albedo = textured ? texture(albedoMap, uv).rgb : vec3(0.62, 0.14, 0.055);
    float metal = textured ? texture(metallicMap, uv).r : metallic;
    float rough = clamp(textured ? texture(roughnessMap, uv).r : roughness, 0.06, 1.0);
    float ao = textured ? texture(aoMap, uv).r : 1.0;
    vec3 f0 = mix(vec3(0.04), albedo, metal);
    vec3 v = normalize(eyePosition - worldPosition);
    float nDotV = max(dot(n, v), 0.0);
    vec3 color = 0.045 * albedo * ao; // 简化环境项，不是 IBL；AO 不作用于直接光。

    for (int i = 0; i < 2; ++i) {
        vec3 toLight = lightPosition[i] - worldPosition;
        float distance2 = dot(toLight, toLight);
        vec3 l = toLight * inversesqrt(max(distance2, 0.0001));
        float nDotL = max(dot(n, l), 0.0);
        if (nDotL <= 0.0 || nDotV <= 0.0) continue;
        vec3 h = normalize(v + l);
        float nDotH = max(dot(n, h), 0.0);
        float vDotH = clamp(dot(v, h), 0.0, 1.0);
        vec3 fresnel = f0 + (1.0 - f0) * pow(1.0 - vDotH, 5.0);
        float geometry = geometrySchlick(nDotV, rough) * geometrySchlick(nDotL, rough);
        vec3 specular = distributionGGX(nDotH, rough) * geometry * fresnel / max(4.0 * nDotV * nDotL, 0.0001);
        vec3 diffuse = (1.0 - fresnel) * (1.0 - metal) * albedo / PI;
        color += (diffuse + specular) * lightIntensity[i] * nDotL / max(distance2, 0.01);
    }

    color = color / (1.0 + color);
    fragColor = vec4(pow(color, vec3(1.0 / 2.2)), 1.0);
}
