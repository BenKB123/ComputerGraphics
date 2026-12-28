#version 330 core

// Four counter-clockwise strip vertices, generated without a vertex buffer.
const vec2 corners[4] = vec2[4](
    vec2(-1, -1), vec2(1, -1), vec2(-1, 1), vec2(1, 1)
);

void main()
{
    gl_Position = vec4(corners[gl_VertexID], 0.0, 1.0);
}
