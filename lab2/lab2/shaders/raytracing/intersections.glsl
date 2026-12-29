#ifndef INTERSECTIONS_GLSL
#define INTERSECTIONS_GLSL
#include "ray_types.glsl"

// Distance-only queries return hi on a miss. Keep both roots for inside rays.
float intersectSphere(Ray r, float radius, float lo, float hi)
{
    float mid = -dot(r.origin, r.direction);
    vec3 nearPoint = r.origin + mid * r.direction;
    float d = radius * radius - dot(nearPoint, nearPoint);
    if (d < 0.0) return hi;
    float halfChord = sqrt(d);
    float t = mid - halfChord;
    if (t <= lo) t = mid + halfChord;
    return t > lo && t < hi ? t : hi;
}

float intersectPlane(Ray r, float lo, float hi)
{
    if (r.direction.y == 0.0) return hi;
    float t = -r.origin.y / r.direction.y;
    return t > lo && t < hi ? t : hi;
}

// Also usable for acceleration bounds: a ray starting inside has a negative entry.
bool boxInterval(Ray r, vec3 extent, out float entry, out float exitT)
{
    entry = -3.4e38;
    exitT = 3.4e38;
    for (int i = 0; i < 3; ++i) {
        float o = r.origin[i], d = r.direction[i];
        if (d == 0.0) { if (abs(o) > extent[i]) return false;
            continue;
        }
        float a = (-extent[i] - o) / d;
        float b = ( extent[i] - o) / d;
        entry = max(entry, min(a,b));
        exitT = min(exitT, max(a,b));
        if (entry > exitT) return false;
    }
    return true;
}

float intersectBox(Ray r, vec3 extent, float lo, float hi)
{
    float entry, exitT;
    if (!boxInterval(r, extent, entry, exitT)) return hi;
    float t = entry > lo ? entry : exitT;
    return t > lo && t < hi ? t : hi;
}

float intersectDisk(Ray r, float y, float radius, float lo, float hi)
{
    if (r.direction.y == 0.0) return hi;
    float t = (y - r.origin.y) / r.direction.y;
    if (t <= lo || t >= hi) return hi;
    vec2 p = r.origin.xz + t * r.direction.xz;
    return dot(p,p) <= radius*radius ? t : hi;
}

float intersectSide(Ray r, float h, float radiusAtZero, float slope, float lo, float hi)
{
    float shift = -dot(r.origin, r.direction);
    vec3 p = r.origin + shift*r.direction;
    vec3 d = r.direction;
    float radius = radiusAtZero + slope*p.y;
    float dr = slope*d.y;
    float a = dot(d.xz,d.xz) - dr*dr;
    float b = dot(p.xz,d.xz) - radius*dr;
    float c = dot(p.xz,p.xz) - radius*radius;

    vec2 roots;
    if (a == 0.0) {
        if (b == 0.0) return hi;
        roots = vec2(-0.5*c/b);
    } else {
        float disc = b*b - a*c;
        if (disc < 0.0) return hi;
        float q = -b - (b < 0.0 ? -sqrt(disc) : sqrt(disc));
        roots = q == 0.0 ? vec2(-b/a) : vec2(q/a, c/q);
    }
    for (int i = 0; i < 2; ++i) {
        float t = shift + roots[i];
        if (t > lo && t < hi && abs(p.y + roots[i]*d.y) <= h) hi = t;
    }
    return hi;
}

float intersectCylinder(Ray r, float radius, float h, float lo, float hi)
{
    hi = intersectDisk(r,-h,radius,lo,hi);
    hi = intersectDisk(r, h,radius,lo,hi);
    return intersectSide(r,h,radius,0.0,lo,hi);
}

float intersectCone(Ray r, float radius, float h, float lo, float hi)
{
    hi = intersectDisk(r,-h,radius,lo,hi);
    return intersectSide(r,h,0.5*radius,-0.5*radius/h,lo,hi);
}

float intersectCapsule(Ray r, float radius, float h, float lo, float hi)
{
    hi = intersectSide(r,h,radius,0.0,lo,hi);
    for (int i = 0; i < 2; ++i) {
        float side = i == 0 ? -1.0 : 1.0;
        Ray cap = r;
        cap.origin.y -= side*h;
        // Reject the hidden half of each sphere, including interior entry roots.
        float lower = lo;
        for (int j = 0; j < 2; ++j) {
            float t = intersectSphere(cap,radius,lower,hi);
            if (t >= hi) break;
            if (side*(cap.origin.y + t*cap.direction.y) >= 0.0) {
                hi = t;
                break;
            }
            lower = t;
        }
    }
    return hi;
}

// Shared by all instances of the five rock meshes. See RockProfile.
uniform vec2 rockLimits[50];
const vec3 rockAxis[10] = vec3[10](
    vec3(1,1,0), vec3(1,-1,0), vec3(1,0,1), vec3(1,0,-1), vec3(0,1,1), vec3(0,1,-1),
    vec3(1,1,1), vec3(1,1,-1), vec3(1,-1,1), vec3(1,-1,-1)
);

float intersectRock(Ray r, vec3 extent, int profile, float lo, float hi)
{
    float entry, exitT;
    if (!boxInterval(r,extent,entry,exitT) || entry >= hi || exitT <= lo) return hi;
    // Leave direction unnormalized so t stays in world units.
    vec3 origin = r.origin / extent;
    vec3 direction = r.direction / extent;
    for (int i = 0; i < 10; ++i) {
        vec2 distances = rockLimits[10*profile+i] - dot(origin,rockAxis[i]);
        float d = dot(direction,rockAxis[i]);
        if (d == 0.0) {
            if (distances.x > 0.0 || distances.y < 0.0) return hi;
            continue;
        }
        vec2 t = distances / d;
        entry = max(entry,min(t.x,t.y));
        exitT = min(exitT,max(t.x,t.y));
        if (entry > exitT) return hi;
    }
    float t = entry > lo ? entry : exitT;
    return t > lo && t < hi ? t : hi;
}

float intersectPrimitive(Ray ray, RayPrimitive shape, float lo, float hi)
{
    mat3 inv = transpose(shape.rotation);
    Ray r = Ray(inv*(ray.origin-shape.center), inv*ray.direction);
    vec3 s = shape.dimensions;
    if (shape.kind == RT_SPHERE) return intersectSphere(r,s.x,lo,hi);
    if (shape.kind == RT_PLANE) return intersectPlane(r,lo,hi);
    if (shape.kind == RT_ROCK) return intersectRock(r,s,shape.profile,lo,hi);
    if (shape.kind == RT_BOX) return intersectBox(r,s,lo,hi);
    if (shape.kind == RT_CYLINDER) return intersectCylinder(r,s.x,s.y,lo,hi);
    if (shape.kind == RT_CONE) return intersectCone(r,s.x,s.y,lo,hi);
    if (shape.kind == RT_CAPSULE) return intersectCapsule(r,s.x,s.y,lo,hi);
    return hi;
}

vec3 localNormal(RayPrimitive shape, vec3 p)
{
    vec3 s = shape.dimensions;
    if (shape.kind == RT_PLANE) return vec3(0,1,0);
    if (shape.kind == RT_SPHERE) return normalize(p);
    if (shape.kind == RT_ROCK) {
        vec3 q = p/s;
        vec3 face = abs(q);
        float closest = 1.0 - max(face.x,max(face.y,face.z));
        vec3 normal = vec3(0);
        for (int i = 0; i < 10; ++i) {
            vec2 gap = abs(rockLimits[10*shape.profile+i] - dot(q,rockAxis[i]));
            float distanceToFace = min(gap.x,gap.y);
            if (distanceToFace < closest) {
                closest = distanceToFace;
                normal = (gap.x < gap.y ? -1.0 : 1.0)*rockAxis[i];
            }
        }
        if (dot(normal,normal) > 0.0) return normalize(normal/s);
    }
    if (shape.kind == RT_BOX || shape.kind == RT_ROCK) {
        vec3 face = abs(p)/s;
        if (face.x >= max(face.y,face.z)) return vec3(sign(p.x),0,0);
        if (face.y >= face.z) return vec3(0,sign(p.y),0);
        return vec3(0,0,sign(p.z));
    }
    if (shape.kind == RT_CAPSULE) {
        p.y -= clamp(p.y,-s.y,s.y);
        return normalize(p);
    }
    if (p.y <= -s.y + RAY_T_MIN) return vec3(0,-1,0);
    if (shape.kind == RT_CYLINDER) {
        if (p.y >= s.y - RAY_T_MIN) return vec3(0,1,0);
        return normalize(vec3(p.x,0,p.z));
    }
    float radial = length(p.xz);
    if (radial == 0.0) return vec3(0,1,0);
    return normalize(vec3(p.x,radial*s.x/(2.0*s.y),p.z));
}
#endif
