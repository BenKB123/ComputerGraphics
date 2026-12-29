#version 330 core
const vec3 lightDirection = vec3(0,-1,0);
#include "../shaders/raytracing/soft_shadows.glsl"
out vec4 result;

void main() {
    Ray ray = Ray(vec3(0), vec3(0,1,0));
    HitRecord hit;
    bool found = traceClosest(ray,0.001,100.0,hit);
    bool valid = found && abs(hit.t-5.0)<0.001 && hit.color.r > 0.99 && hit.normal.y < -0.99;
    Ray corner = Ray(vec3(.8,0,.8),ray.direction);
    valid = valid && !traceAny(corner,0.001,100.0);
    Ray slope = Ray(vec3(.25,0,.25),ray.direction);
    valid = valid && traceClosest(slope,0.001,100.0,hit)
            && abs(hit.t-5.5)<.001 && dot(hit.normal,normalize(vec3(1,-1,1)))>.999;
    vec3 up = vec3(0,1,0);
    float centre = sceneryShadow(vec3(0),up);
    float edge = sceneryShadow(vec3(.94,0,0),up);
    float clearSky = sceneryShadow(vec3(3,0,0),up);
    bool shadowOK = found ? (centre == 1.0 && edge > 0.0 && edge < 1.0)
                          : (centre == 0.0 && edge == 0.0);
    result = vec4(float(valid), float(traceAny(ray,0.001,6.0)),
                  float(traceAny(ray,0.001,4.0) || !shadowOK || clearSky != 0.0), 1.0);
}
