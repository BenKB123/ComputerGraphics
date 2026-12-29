#version 330 core
layout(location = 0) in vec3 vertexPosition;
uniform mat4 MVP;
out vec3 skyDirection;

void main()
{
    skyDirection = vertexPosition;
    gl_Position = MVP * vec4(vertexPosition, 1.0);
}
