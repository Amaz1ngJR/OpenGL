#version 330 core
layout(location = 0) in vec3 position;
layout(location = 1) in vec2 uv;

out vec2 texCoord;
out vec3 tangentView;
out vec3 tangentLight;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform vec3 lightPos;
uniform vec3 viewPos;

void main() {
    vec4 worldPos = model * vec4(position, 1.0);
    // This quad's U/V follow local +X/+Y. Its rigid model transform rotates that orthonormal basis into world space.
    mat3 worldToTangent = transpose(mat3(model));
    texCoord = uv;
    tangentView = worldToTangent * (viewPos - worldPos.xyz);
    tangentLight = worldToTangent * (lightPos - worldPos.xyz);
    gl_Position = projection * view * worldPos;
}
