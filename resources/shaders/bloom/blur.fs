#version 330 core
in vec2 texCoord;
uniform sampler2D image;
uniform bool horizontal;
out vec4 fragColor;

// 一维高斯核的归一化权重（中心 ±1..4 像素）。二维高斯可分解为横竖两次一维卷积，
// 结果相同，但每像素采样次数从 9x9 降到 2x9。
const float weights[5] = float[](.227027, .1945946, .1216216, .054054, .016216);

void main() {
    // 用纹理实际尺寸换算像素步长：窗口变化或半分辨率目标都不需要额外 uniform。
    vec2 texel = 1.0 / vec2(textureSize(image, 0));
    vec2 direction = horizontal ? vec2(texel.x, 0.0) : vec2(0.0, texel.y);
    vec3 result = texture(image, texCoord).rgb * weights[0];
    for (int i = 1; i < 5; ++i) {
        result += texture(image, texCoord + direction * float(i)).rgb * weights[i];
        result += texture(image, texCoord - direction * float(i)).rgb * weights[i];
    }
    fragColor = vec4(result, 1.0);
}
