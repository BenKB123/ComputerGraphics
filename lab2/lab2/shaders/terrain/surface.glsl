#include "../lighting/lighting.glsl"
in vec4 lightSpacePosition;
in vec3 worldNormal;
in vec3 worldPosition;
out vec3 finalColor;
uniform sampler2D textureSampler;
uniform bool useTexture;
uniform vec3 lake;

float snowCoverage()
{
    float shore = distance(worldPosition.xz, lake.xy) - lake.z;
    float edge = max(0.5 * fwidth(shore), 0.001);
    return smoothstep(-edge, edge, shore);
}

vec3 terrainAlbedo(float snow)
{
    vec3 albedo = useTexture ? texture(textureSampler, worldPosition.xz / 100.0).rgb : vec3(1);
    return mix(vec3(0.085, 0.46, 0.87), albedo, snow);
}
