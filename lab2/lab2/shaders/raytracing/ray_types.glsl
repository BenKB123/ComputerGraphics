#ifndef RAY_TYPES_GLSL
#define RAY_TYPES_GLSL

// Directions are unit length, distances use world units
struct Ray {
    vec3 origin;
    vec3 direction;
};

struct HitRecord {
    float t;
    vec3 position;
    vec3 normal; 
    vec3 color;
    int primitiveID;
    bool frontFace;
    vec3 emission;
};

const int RT_SPHERE = 0;
const int RT_PLANE = 1;
const int RT_BOX = 2;
const int RT_CYLINDER = 3;
const int RT_CONE = 4;
const int RT_CAPSULE = 5;
const int RT_ROCK = 6;


struct RayPrimitive {
    int kind;
    vec3 color;
    vec3 center;
    mat3 rotation;
    vec3 dimensions;
    int profile;
    float emissionStrength;
};

const float RAY_T_MIN = 0.001;

Ray spawnRay(vec3 position, vec3 normal, vec3 outgoing)
{
    vec3 a = abs(position);
    float bias = max(RAY_T_MIN, 1e-6 * max(a.x, max(a.y, a.z)));
    vec3 offset = (dot(normal, outgoing) < 0.0 ? -bias : bias) * normal;
    return Ray(position + offset, normalize(outgoing));
}
#endif
