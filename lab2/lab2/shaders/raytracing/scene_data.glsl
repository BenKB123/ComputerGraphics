#ifndef SCENE_DATA_GLSL
#define SCENE_DATA_GLSL
#include "ray_types.glsl"

uniform samplerBuffer raySceneData;
uniform int rayObjectCount;

struct RayObject {
    vec3 center;
    vec3 halfExtent;
    int first;
    int count;
};

RayObject loadRayObject(int index)
{
    vec4 a = texelFetch(raySceneData, 2*index);
    vec4 b = texelFetch(raySceneData, 2*index+1);
    return RayObject(a.xyz,b.xyz,int(a.w),int(b.w));
}

mat3 rayRotation(vec4 q)
{
    vec3 v = q.xyz;
    mat3 crossV = mat3(0,v.z,-v.y, -v.z,0,v.x, v.y,-v.x,0);
    return mat3(1.0) + 2.0 * (q.w * crossV + crossV * crossV);
}

RayPrimitive loadRayPrimitive(int index)
{
    int offset = 2*rayObjectCount + 4*index;
    vec4 centerKind = texelFetch(raySceneData,offset);
    vec4 dimensions = texelFetch(raySceneData,offset+1);
    vec4 rotation = texelFetch(raySceneData,offset+2);
    vec4 material = texelFetch(raySceneData,offset+3);
    return RayPrimitive(int(centerKind.w),material.rgb,centerKind.xyz,rayRotation(rotation),
                        dimensions.xyz,int(dimensions.w),material.a);
}
#endif
