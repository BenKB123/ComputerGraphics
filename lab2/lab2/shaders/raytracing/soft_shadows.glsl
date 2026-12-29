#include "scene_queries.glsl"

uniform sampler2D skierShadowMap;

const int sunSamples = 32; // One bit per direction in the 32-bit mask.
const float sunRadius = 0.11; // Tangent of the apparent half-angle, exaggerated for snow.

// Randomly rotate an equal-area spiral per world-space cell. The pattern
// stays fixed as the camera moves, without a temporal history buffer.
float sunRotation(vec2 position)
{
    uvec2 cell = uvec2(ivec2(floor(position * 2.0)));
    uint h = cell.x * 1597334677u ^ cell.y * 3812015801u;
    h = (h ^ (h >> 16u)) * 2246822519u;
    return float(h >> 8u) * (6.2831853 / 16777216.0);
}

float sceneryShadow(vec3 position, vec3 normal)
{
    vec3 sun = -lightDirection;
    vec3 origin = spawnRay(position,normal,sun).origin;
    vec3 reference = abs(sun.y) > 0.99 ? vec3(1,0,0) : vec3(0,1,0);
    vec3 right = normalize(cross(sun,reference));
    vec3 up = cross(right,sun);
    float phase = sunRotation(position.xz);
    uint blocked = 0u;
    int count = 0;
    // Test the whole bundle against each bounding sphere once. A point
    // within the sphere can be at most (along + radius) units down the axis.
    for (int i = 0; i < rayObjectCount; ++i) {
        RayObject obj = loadRayObject(i);
        vec3 delta = obj.center - origin;
        float along = dot(delta,sun);
        float radius = length(obj.halfExtent);
        if (along + radius <= 0.0) continue;
        vec3 offset = delta - along*sun;
        float reach = radius + sunRadius*(along+radius);
        if (dot(offset,offset) > reach*reach) continue;

        for (int j = 0; j < sunSamples; ++j) {
            uint bit = 1u << j;
            if ((blocked & bit) != 0u) continue;
            float angle = phase + 2.39996323 * float(j);
            float r = sunRadius * sqrt((float(j)+0.5)/float(sunSamples));
            vec3 dir = normalize(sun + r*(cos(angle)*right + sin(angle)*up));
            float entry, exitT;
            if (!boxInterval(Ray(-delta,dir),obj.halfExtent,entry,exitT) || exitT <= RAY_T_MIN)
                continue;
            float limit = exitT + 0.01;
            if (traceObject(Ray(origin,dir),obj,RAY_T_MIN,limit,true) >= 0) {
                blocked |= bit;
                if (++count == sunSamples) return 1.0;
            }
        }
    }
    return float(count) / float(sunSamples);
}
