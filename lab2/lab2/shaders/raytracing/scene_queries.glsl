#ifndef SCENE_QUERIES_GLSL
#define SCENE_QUERIES_GLSL
#include "intersections.glsl"
#include "scene_data.glsl"

// The caller has already checked the object bounds.
int traceObject(Ray ray, RayObject obj, float tMin, inout float tMax, bool anyHit)
{
    int closest = -1;
    for (int j = obj.first; j < obj.first + obj.count; ++j) {
        float t = intersectPrimitive(ray,loadRayPrimitive(j),tMin,tMax);
        if (t < tMax) {
            if (anyHit) return j;
            closest = j;
            tMax = t;
        }
    }
    return closest;
}

// Both queries share traversal. Visibility rays can exit without building a hit record.
int traceIndex(Ray ray, float tMin, inout float tMax, bool anyHit)
{
    int closest = -1;
    for (int i = 0; i < rayObjectCount; ++i) {
        RayObject obj = loadRayObject(i);
        float entry, exitT;
        Ray local = Ray(ray.origin - obj.center, ray.direction);
        if (!boxInterval(local,obj.halfExtent,entry,exitT)) continue;
        if (entry >= tMax || exitT <= tMin) continue;
        int index = traceObject(ray,obj,tMin,tMax,anyHit);
        if (index >= 0) {
            if (anyHit) return index;
            closest = index;
        }
    }
    return closest;
}

bool traceAny(Ray ray, float tMin, float tMax)
{
    return traceIndex(ray,tMin,tMax,true) >= 0;
}

bool traceClosest(Ray ray, float tMin, float tMax, out HitRecord hit)
{
    int closest = traceIndex(ray,tMin,tMax,false);
    if (closest < 0) return false;
    RayPrimitive shape = loadRayPrimitive(closest);
    vec3 position = ray.origin + tMax*ray.direction;
    vec3 local = transpose(shape.rotation)*(position-shape.center);
    vec3 outward = shape.rotation * localNormal(shape, local);
    bool front = dot(ray.direction,outward) < 0.0;
    hit = HitRecord(tMax,position,front ? outward : -outward,shape.color,closest,front,
                    shape.color * shape.emissionStrength);
    return true;
}
#endif
