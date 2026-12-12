#version 330 core
layout (location = 0) in vec3 position;
layout (location = 1) in vec3 tangent;
layout (location = 2) in vec2 texCoord;

out vec3 worldPosition;
out vec3 worldNormal;
out vec3 worldTangent;
out vec2 uv;

uniform mat4 viewProjection;
uniform vec3 center;
uniform float radius;

void main() {
    worldPosition = center + position * radius;
    worldNormal = position;
    worldTangent = tangent;
    uv = texCoord;
    gl_Position = viewProjection * vec4(worldPosition, 1.0);
}
