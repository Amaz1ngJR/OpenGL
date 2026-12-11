#version 330 core
in vec2 texCoord;
uniform sampler2D hdrColor;
uniform bool toneMapping;
uniform float exposure;
out vec4 fragColor;

void main() {
    vec3 linear = texture(hdrColor, texCoord).rgb;
    vec3 mapped = toneMapping ? vec3(1.0) - exp(-linear * exposure) : clamp(linear, 0.0, 1.0);
    fragColor = vec4(pow(mapped, vec3(1.0 / 2.2)), 1.0);
}
