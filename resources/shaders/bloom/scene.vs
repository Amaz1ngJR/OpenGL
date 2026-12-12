#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
uniform mat4 model, viewProjection;
out vec3 worldPos, worldNormal;
out vec2 texCoord;

void main() {
    worldPos = vec3(model * vec4(position, 1.0));
    // 非均匀缩放会让法线方向偏离平移矩阵，必须用 model 左上 3x3 的逆转置变换。
    worldNormal = normalize(transpose(inverse(mat3(model))) * normal);
    texCoord = uv;
    gl_Position = viewProjection * vec4(worldPos, 1.0);
}
