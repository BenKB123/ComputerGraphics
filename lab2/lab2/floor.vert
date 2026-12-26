#version 330 core
layout(location = 0) in vec3 vertexPosition;

uniform mat4 MVP;
uniform mat4 model;
uniform mat4 lightSpaceMatrix;

out vec4 lightSpacePosition;
out vec3 worldNormal;
out vec2 uv;

void main()
{
    // The floor box stores four consecutive vertices per face.
    const vec3 normals[6] = vec3[6](
        vec3(0,0,1), vec3(0,0,-1), vec3(-1,0,0),
        vec3(1,0,0), vec3(0,1,0), vec3(0,-1,0));
    vec4 position = vec4(vertexPosition, 1.0);
    worldNormal = transpose(inverse(mat3(model))) * normals[gl_VertexID / 4];
    lightSpacePosition = lightSpaceMatrix * model * position;
    uv = vec2(0.0);
    gl_Position = MVP * position;
}
