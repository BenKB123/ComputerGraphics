#version 330 core
#include "ssao_common.glsl"

uniform mat4 projection;
uniform mat4 view;
uniform sampler2D rotationMap;
uniform vec4 kernel[12];
const float bias = 0.5;
out float visibility;

void main()
{
    ivec2 cell = ivec2(gl_FragCoord.xy);
    ivec2 pixel = sourcePixel(cell);
    float depth = texelFetch(sceneDepth,pixel,0).r;
    visibility = 1.0;
    if (depth >= 1.0) return;

    vec3 origin = viewPosition(pixel,depth);
    if (beyondAoRange(origin)) return;
    vec3 n = normalize(mat3(view)*texelFetch(normalMap,pixel,0).xyz);
    vec3 axis = abs(n.z)<0.99 ? vec3(0,0,1) : vec3(0,1,0);
    vec3 t = normalize(cross(axis,n));
    vec2 spin = texelFetch(rotationMap,cell%4,0).xy;
    t = t*spin.x + cross(n,t)*spin.y;
    mat3 basis = mat3(t,cross(n,t),n);

    float blocked = 0.0;
    for (int i = 0; i < kernel.length(); ++i) {
        vec3 probe = origin + radius*(basis*kernel[i].xyz);
        vec4 clip = projection*vec4(probe,1);
        if (clip.w <= 0.0 || any(greaterThanEqual(abs(clip.xyz),vec3(clip.w)))) continue;
        vec2 uv = 0.5*(clip.xy/clip.w+1.0);
        ivec2 at = min(ivec2(uv*textureSize(sceneDepth,0)),textureSize(sceneDepth,0)-1);
        float d = texelFetch(sceneDepth,at,0).r;
        if (d >= 1.0) continue;
        vec3 surface = viewPosition(at,d);
        vec3 delta = surface-origin;
        // The camera looks along -Z. Reject the receiver itself on grazing slopes.
        if (surface.z >= probe.z+bias && dot(delta,n)>bias)
            blocked += 1.0-smoothstep(radius*0.5,radius,length(delta));
    }
    visibility = 1.0-blocked/float(kernel.length());
}
