#version 330 core

in vec3 color;
in vec2 uv;
uniform sampler2D textureSampler;
uniform bool useTexture;
out vec3 finalColor;

void main()
{
    finalColor = useTexture ? color * texture(textureSampler, uv).rgb : color;
}
