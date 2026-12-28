#version 330 core

uniform sampler2D hdrScene;
uniform sampler2D sceneDepth;
out vec4 finalColor;

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    vec3 linear = texelFetch(hdrScene, pixel, 0).rgb;
    // The sky atlas already has display-range brightness and writes no depth.
    if (texelFetch(sceneDepth, pixel, 0).r < 1.0)
        linear = linear / (1.0 + linear);
    finalColor = vec4(pow(max(linear, vec3(0.0)), vec3(1.0 / 2.2)), 1.0);
}
