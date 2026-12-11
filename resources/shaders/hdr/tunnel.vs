#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
uniform mat4 model, viewProjection;
out vec3 worldPos, inwardNormal;
out vec2 texCoord;

void main() {
    worldPos = vec3(model * vec4(position, 1.0));
    inwardNormal = -normalize(transpose(inverse(mat3(model))) * normal);
    // 按世界尺寸平铺木纹，避免拉长立方体时纹理一起拉伸。
    texCoord = (abs(normal.x) > 0.5 ? worldPos.zy :
                abs(normal.y) > 0.5 ? worldPos.xz : worldPos.xy) * 0.5;
    gl_Position = viewProjection * vec4(worldPos, 1.0);
}
