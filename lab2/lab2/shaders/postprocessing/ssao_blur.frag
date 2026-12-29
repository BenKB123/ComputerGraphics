#version 330 core
#include "ssao_common.glsl"

uniform sampler2D rawVisibility;
out float visibility;

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    float depth = texelFetch(sceneDepth,pixel,0).r;
    visibility = 1.0;
    if (depth >= 1.0) return;

    vec3 origin = viewPosition(pixel,depth);
    if (beyondAoRange(origin)) return;
    float z = origin.z;
    vec3 normal = texelFetch(normalMap,pixel,0).xyz;
    float sum = 0.0, total = 0.0;
    // Samples lie at full-resolution pixels 2*cell+1. Use the four nearest
    // cells, giving less weight to neighbours across depth or normal edges.
    ivec2 first = ivec2(floor((vec2(pixel)-1.0)*0.5));
    ivec2 last = textureSize(rawVisibility,0)-1;
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 2; ++x) {
            ivec2 cell = clamp(first+ivec2(x,y),ivec2(0),last);
            ivec2 at = sourcePixel(cell);
            float d = texelFetch(sceneDepth,at,0).r;
            if (d >= 1.0) continue;
            vec2 offset = vec2(at-pixel);
            float dz = (viewPosition(at,d).z-z)/(radius*0.35);
            float alignment = dot(normal,texelFetch(normalMap,at,0).xyz);
            float weight = exp(-0.15*dot(offset,offset)-dz*dz)*smoothstep(0.65,1.0,alignment);
            sum += weight*texelFetch(rawVisibility,cell,0).r;
            total += weight;
        }
    if (total > 0.001) visibility = sum/total;
}
