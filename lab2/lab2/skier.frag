#version 330 core
#include "shaders/lighting/lighting.glsl"

in vec4 lightSpacePosition;
in vec3 worldNormal;
out vec3 finalColor;

uniform sampler2D textureSampler;
uniform bool useTexture;
uniform vec3 solidColor = vec3(1.0);
in vec2 uv;

void main()
{
    vec3 baseColor = useTexture ? texture(textureSampler, uv).rgb : solidColor;
    finalColor = directLighting(baseColor, worldNormal, lightSpacePosition);
}
