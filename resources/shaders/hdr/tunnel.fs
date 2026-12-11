#version 330 core
in vec3 worldPos, inwardNormal;
in vec2 texCoord;
uniform sampler2D wood;
uniform vec3 lightPos[3], lightColor[3];
out vec4 fragColor;

void main() {
    vec3 irradiance = vec3(0.035);
    for (int i = 0; i < 3; ++i) {
        vec3 delta = lightPos[i] - worldPos;
        float r2 = max(dot(delta, delta), 0.01);
        float diffuse = max(dot(normalize(inwardNormal), delta * inversesqrt(r2)), 0.0);
        irradiance += lightColor[i] * diffuse / r2;
    }
    fragColor = vec4(texture(wood, texCoord).rgb * irradiance, 1.0);
}
