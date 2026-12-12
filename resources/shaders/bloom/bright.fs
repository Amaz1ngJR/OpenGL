#version 330 core
in vec2 texCoord;
uniform sampler2D hdrColor;
uniform float threshold;
out vec4 fragColor;

void main() {
    vec3 color = texture(hdrColor, texCoord).rgb;
    // 亮度按人眼敏感度加权：绿色最亮、蓝色最暗，不能简单取 RGB 平均值。
    float luma = dot(color, vec3(0.2126, 0.7152, 0.0722));
    // 只保留超过阈值的部分：阈值以下为 0，阈值以上按“超出量 / 总亮度”缩放。
    // 直接复制整个颜色会让暗部也参与模糊，出现整体发灰的光晕。
    float weight = max(luma - threshold, 0.0) / max(luma, 1e-4);
    fragColor = vec4(color * weight, 1.0);
}
