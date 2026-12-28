#version 330 core
#include "shaders/lighting/lighting.glsl"

in vec4 lightSpacePosition;
in vec3 worldNormal;
out vec3 finalColor;

uniform sampler2D textureSampler;
uniform bool useTexture;
uniform vec3 lake; // Centre in XZ and radius in world units.
uniform vec3 cameraPosition;
in vec3 worldPosition;

void main()
{
    vec2 xz = worldPosition.xz;
    vec3 snowColor = useTexture ? texture(textureSampler, xz / 100.0).rgb : vec3(1.0);
    float shore = distance(xz, lake.xy) - lake.z;
    float edge = max(0.5 * fwidth(shore), 0.001);
    float snow = smoothstep(-edge, edge, shore);
    vec3 baseColor = mix(vec3(0.085, 0.46, 0.87), snowColor, snow);
    finalColor = directLighting(baseColor, worldNormal, lightSpacePosition);
}
