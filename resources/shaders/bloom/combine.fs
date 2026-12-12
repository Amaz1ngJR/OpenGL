#version 330 core
in vec2 texCoord;
uniform sampler2D hdrColor;
uniform sampler2D bloomColor;
uniform bool bloomEnabled;
uniform float bloomStrength;
uniform float exposure;
out vec4 fragColor;

void main() {
    // 合成仍在线性 HDR 空间进行：光晕是额外叠加的光能，不能先编码再加。
    vec3 linear = texture(hdrColor, texCoord).rgb;
    if (bloomEnabled) linear += texture(bloomColor, texCoord).rgb * bloomStrength;
    // 与 HDR 场景相同的指数色调映射，最后手动做伽马编码输出到窗口。
    vec3 mapped = vec3(1.0) - exp(-linear * exposure);
    fragColor = vec4(pow(mapped, vec3(1.0 / 2.2)), 1.0);
}
