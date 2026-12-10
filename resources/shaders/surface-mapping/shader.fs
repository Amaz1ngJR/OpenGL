#version 330 core
in vec2 texCoord;
in vec3 tangentView;
in vec3 tangentLight;
out vec4 fragColor;

uniform sampler2D colorMap;
uniform sampler2D normalMap;
uniform sampler2D depthMap;
uniform bool useNormalMap;
uniform bool useParallaxMap;
uniform float depthScale;

vec2 parallaxUV(vec2 uv, vec3 viewDir, vec2 dx, vec2 dy) {
    // The depth texture stores raised bricks as black and recessed mortar as white.
    float layerCount = ceil(mix(32.0, 12.0, viewDir.z));
    float stepDepth = 1.0 / layerCount;
    vec2 stepUV = viewDir.xy / max(viewDir.z, 0.2) * depthScale * stepDepth;
    float rayDepth = 0.0;
    float surfaceDepth = textureGrad(depthMap, uv, dx, dy).r;
    float previousGap = 0.0;
    for (int i = 0; i < 32 && rayDepth < surfaceDepth; ++i) {
        previousGap = surfaceDepth - rayDepth;
        uv -= stepUV;
        rayDepth += stepDepth;
        surfaceDepth = textureGrad(depthMap, uv, dx, dy).r;
    }
    float gap = rayDepth - surfaceDepth;
    return uv + stepUV * clamp(gap / max(gap + previousGap, 0.00001), 0.0, 1.0);
}

void main() {
    vec3 viewDir = normalize(tangentView);
    vec2 dx = dFdx(texCoord);
    vec2 dy = dFdy(texCoord);
    vec2 uv = texCoord;
    if (useParallaxMap && depthScale > 0.0 && viewDir.z > 0.0) {
        uv = parallaxUV(uv, viewDir, dx, dy);
        if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) discard;
    }

    vec3 color = textureGrad(colorMap, uv, dx, dy).rgb;
    vec3 normal = vec3(0.0, 0.0, 1.0);
    if (useNormalMap) normal = normalize(textureGrad(normalMap, uv, dx, dy).rgb * 2.0 - 1.0);
    vec3 lightDir = normalize(tangentLight);
    float diffuse = max(dot(normal, lightDir), 0.0);
    float specular = diffuse > 0.0 ? pow(max(dot(normal, normalize(lightDir + viewDir)), 0.0), 32.0) : 0.0;
    fragColor = vec4(color * (0.25 + 0.75 * diffuse) + vec3(0.12 * specular), 1.0);
}
