#include "scene_queries.glsl"
#include "../environment.glsl"

uniform vec3 cameraPosition;
uniform mat4 lightSpaceMatrix;
const float reflectionRange = 2500.0;

// The post-process applies Reinhard to depth-writing geometry. Undo it for
// display-range sky samples so they match the visible sky.
vec3 sceneValue(vec3 displayLinear)
{
    return displayLinear / max(vec3(0.001), 1.0 - displayLinear);
}

float iceFresnel(float cosTheta)
{
    return 0.018 + 0.982 * pow(1.0 - clamp(cosTheta,0.0,1.0),5.0);
}

vec3 lakeReflection(vec3 position, vec3 normal, out vec3 emission)
{
    emission = vec3(0);
    vec3 incident = normalize(position - cameraPosition);
    Ray ray = spawnRay(position,normal,reflect(incident,normal));

    HitRecord hit;
    vec3 reflected;
    if (traceClosest(ray,RAY_T_MIN,reflectionRange,hit)) {
        vec4 lightPos = lightSpaceMatrix * vec4(hit.position, 1.0);
        emission = hit.emission;
        reflected = directLighting(hit.color, hit.normal, lightPos) + emission;
    } else {
        reflected = sceneValue(sampleEnvironment(ray.direction));
    }
    return reflected;
}
