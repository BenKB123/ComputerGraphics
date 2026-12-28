#version 330 core

in vec3 color;
in vec2 uv;
uniform sampler2D textureSampler;
uniform bool useTexture;
out vec3 finalColor;

void main()
{
    vec3 sky = useTexture ? color * texture(textureSampler, uv).rgb : color;
    // Convert the display-encoded atlas to linear colour for the HDR scene.
    finalColor = pow(sky, vec3(2.2));
}
