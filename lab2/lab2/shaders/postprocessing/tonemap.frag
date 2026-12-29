#version 330 core

uniform sampler2D hdrScene;
uniform sampler2D sceneDepth;
uniform sampler2D ambientScene;
uniform sampler2D visibilityMap;
uniform sampler2D bloomTexture;
uniform bool bloomEnabled;
const float bloomStrength = 0.45;
const float aoStrength = 1.0;
out vec4 finalColor;

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    vec3 linear = texelFetch(hdrScene, pixel, 0).rgb;
    vec3 glow = vec3(0);
    if (bloomEnabled) {
        vec2 uv = gl_FragCoord.xy / vec2(textureSize(hdrScene,0));
        glow = texture(bloomTexture,uv).rgb * bloomStrength;
    }

    if (texelFetch(sceneDepth, pixel, 0).r < 1.0) {
        float visibility = texelFetch(visibilityMap,pixel,0).r;
        // Limit occlusion to the ambient contribution, even at high strength.
        float occlusion = clamp(aoStrength * (1.0-visibility), 0.0, 1.0);
        linear -= occlusion * texelFetch(ambientScene,pixel,0).rgb;
        linear += glow;
        linear = linear / (1.0 + linear);
    } else {
        // The sky already uses display-range brightness.
        linear += glow / (1.0 + glow);
    }
    finalColor = vec4(pow(max(linear, vec3(0.0)), vec3(1.0 / 2.2)), 1.0);
}
