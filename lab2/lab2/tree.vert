#version 330 core
layout(location = 0) in vec3 vertexPosition;
layout(location = 1) in vec3 vertexNormal;
layout(location = 2) in vec4 baseHeight;
layout(location = 3) in vec2 yaw;

layout(location = 4) in vec2 vertexUV;

uniform mat4 VP;
uniform mat4 lightSpaceMatrix;
out vec4 lightSpacePosition;
out vec3 worldNormal;
out vec2 uv;

void main()
{
    mat2 rotation = mat2(yaw.x, -yaw.y, yaw.y, yaw.x);
    vec3 local = vertexPosition;
    local.xz = rotation * local.xz;
    vec4 world = vec4(baseHeight.xyz + local * baseHeight.w, 1.0);
    worldNormal = vertexNormal;
    worldNormal.xz = rotation * vertexNormal.xz;
    lightSpacePosition = lightSpaceMatrix * world;
    uv = vertexUV;
    gl_Position = VP * world;
}
