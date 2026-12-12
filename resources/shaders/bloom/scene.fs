#version 330 core
in vec3 worldPos, worldNormal;
in vec2 texCoord;
uniform sampler2D wood;
uniform vec3 lightPos[4], lightColor[4];
out vec4 fragColor;

void main() {
    vec3 normal = normalize(worldNormal);
    vec3 albedo = texture(wood, texCoord).rgb;
    // 极弱环境光让远离灯光的木箱轮廓仍可辨认；主要亮度来自四盏彩色点光源。
    vec3 irradiance = vec3(0.02);
    for (int i = 0; i < 4; ++i) {
        vec3 delta = lightPos[i] - worldPos;
        // 平方反比衰减是 HDR 场景的关键：灯附近亮度远大于 1，才会触发泛光；
        // 距离下限避免灯所在位置除零。
        float r2 = max(dot(delta, delta), 0.05);
        float diffuse = max(dot(normal, delta * inversesqrt(r2)), 0.0);
        irradiance += lightColor[i] * diffuse / r2;
    }
    fragColor = vec4(albedo * irradiance, 1.0);
}
