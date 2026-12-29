#version 330 core
#include "shaders/lighting/lighting.glsl"

in vec4 lightSpacePosition;
in vec3 worldNormal;
#include "shaders/scene_outputs.glsl"

uniform sampler2D textureSampler;
uniform bool useTexture;
uniform float emissionStrength = 0.0;
uniform vec3 solidColor = vec3(1.0);
in vec2 uv;

void main()
{
    vec3 baseColor = useTexture ? texture(textureSampler, uv).rgb : solidColor;
    sceneNormal = normalize(worldNormal);
    sceneAmbient = ambientLight(baseColor);
    sceneEmission = baseColor * emissionStrength;
    finalColor = directLighting(baseColor, worldNormal, lightSpacePosition) + sceneEmission;
}
