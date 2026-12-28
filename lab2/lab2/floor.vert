#version 330 core
layout(location = 0) in vec3 vertexPosition;
layout(location = 1) in vec3 vertexNormal;

uniform mat4 VP;
uniform mat4 lightSpaceMatrix;

out vec4 lightSpacePosition;
out vec3 worldNormal;
out vec2 uv;

void main()
{
    vec4 position = vec4(vertexPosition, 1.0);
    worldNormal = vertexNormal;
    lightSpacePosition = lightSpaceMatrix * position;
    // World-space mapping keeps the snow aligned across chunk edges.
    uv = vertexPosition.xz / 100.0;
    gl_Position = VP * position;
}
