#ifndef SCENE_QUERIES_GLSL
#define SCENE_QUERIES_GLSL
#include "intersections.glsl"

int rayPrimitiveCount();
RayPrimitive loadRayPrimitive(int index);

bool traceAny(Ray ray, float tMin, float tMax)
{
    int count = rayPrimitiveCount();
    for (int i = 0; i < count; ++i) {
        if (intersectPrimitive(ray,loadRayPrimitive(i),tMin,tMax) < tMax)
            return true;
    }
    return false;
}

bool traceClosest(Ray ray, float tMin, float tMax, out HitRecord hit)
{
    int closest = -1;
    int count = rayPrimitiveCount();
    for (int i = 0; i < count; ++i) {
        float t = intersectPrimitive(ray,loadRayPrimitive(i),tMin,tMax);
        if (t < tMax) {
            closest = i;
            tMax = t;
        }
    }
    if (closest < 0) return false;

    RayPrimitive shape = loadRayPrimitive(closest);
    vec3 position = ray.origin + tMax*ray.direction;
    vec3 local = transpose(shape.rotation)*(position-shape.center);
    vec3 outward = shape.rotation * localNormal(shape, local);
    bool front = dot(ray.direction,outward) < 0.0;
    hit = HitRecord(tMax,position,front ? outward : -outward,shape.materialID,closest,front);
    return true;
}
#endif
