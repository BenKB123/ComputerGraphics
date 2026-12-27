#pragma once

// World units: one ski is about 120 units long. Keep curvature gentle over its length.
inline float getTerrainHeight(float x, float z) {
    return 74.f * std::sin(.0035f * x)
         + 96.f * std::cos(.003f * z)
         - 38.f * std::sin(.004f * (x + z));
}

inline glm::vec3 terrainNormal(float x, float z) {
    // Analytic partial derivatives of getTerrainHeight.
    const float diagonal = -.152f * std::cos(.004f * (x + z));
    const float dx = .259f * std::cos(.0035f * x) + diagonal;
    const float dz = -.288f * std::sin(.003f * z) + diagonal;
    return glm::normalize(glm::vec3(-dx, 1, -dz));
}

inline glm::mat4 terrainFrame(glm::vec3 position, float heading) {
    const auto normal = terrainNormal(position.x, position.z);
    glm::vec3 forward(std::sin(heading), 0, std::cos(heading));
    // Preserve the horizontal bearing by solving dot(forward, normal) = 0.
    forward.y = -glm::dot(forward, normal) / normal.y;
    forward = glm::normalize(forward);
    return glm::mat4(glm::vec4(glm::cross(normal, forward), 0), glm::vec4(normal, 0),
                     glm::vec4(forward, 0), glm::vec4(position, 1));
}

struct Terrain {
    static constexpr int cells = 48, step = 8, size = cells * step;
    static constexpr int radius = 4, diameter = radius * 2 + 1;
    struct Vertex { glm::vec3 position, normal; };
    struct Chunk {
        GLuint vao = 0, vbo = 0;
        int x = 0, z = 0;
        bool loaded = false;
    };
    Chunk chunks[diameter * diameter];
    GLuint indices = 0, program = 0;
    int centerX = 0, centerZ = 0;
    bool ready = false;

    void initialize(GLuint shader) {
        program = shader;
        std::vector<GLushort> triangles;
        for (int z = 0; z < cells; ++z) {
            for (int x = 0; x < cells; ++x) {
                const int a = z * (cells + 1) + x, b = a + cells + 1;
                for (int i : {a,b,a+1, a+1,b,b+1}) triangles.push_back(GLushort(i));
            }
        }
        // Every tile has the same topology. Upload the shared indices once.
        glGenBuffers(1, &indices);
        glBindBuffer(GL_ARRAY_BUFFER, indices);
        glBufferData(GL_ARRAY_BUFFER, triangles.size()*sizeof(GLushort), triangles.data(), GL_STATIC_DRAW);
        for (auto& chunk : chunks) {
            glGenVertexArrays(1, &chunk.vao);
            glBindVertexArray(chunk.vao);
            glGenBuffers(1, &chunk.vbo);
            glBindBuffer(GL_ARRAY_BUFFER, chunk.vbo);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indices);
            glEnableVertexAttribArray(0);
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), BUFFER_OFFSET(offsetof(Vertex,normal)));
        }
        glBindVertexArray(0);
    }

    static int slot(int coordinate) {
        return (coordinate % diameter + diameter) % diameter;
    }

    void update(glm::vec3 position) {
        const int cx = int(std::floor(position.x / size));
        const int cz = int(std::floor(position.z / size));
        if (ready && cx == centerX && cz == centerZ) return;
        ready = true;
        centerX = cx;
        centerZ = cz;
        std::vector<Vertex> vertices;
        vertices.reserve((cells+1)*(cells+1));
        for (int z = cz-radius; z <= cz+radius; ++z) {
            for (int x = cx-radius; x <= cx+radius; ++x) {
                // A sliding square of world tiles maps one-to-one onto this ring buffer.
                auto& chunk = chunks[slot(z)*diameter + slot(x)];
                if (chunk.loaded && chunk.x == x && chunk.z == z) continue;
                chunk.loaded = true;
                chunk.x = x;
                chunk.z = z;
                vertices.clear();
                for (int j = 0; j <= cells; ++j) {
                    for (int i = 0; i <= cells; ++i) {
                        const float wx = float(x*size + i*step), wz = float(z*size + j*step);
                        vertices.push_back({{wx,getTerrainHeight(wx,wz),wz},terrainNormal(wx,wz)});
                    }
                }
                glBindBuffer(GL_ARRAY_BUFFER, chunk.vbo);
                glBufferData(GL_ARRAY_BUFFER, vertices.size()*sizeof(Vertex), vertices.data(), GL_DYNAMIC_DRAW);
            }
        }
    }

    void render(const glm::mat4& vp, const Sunlight& sun) const {
        glUseProgram(program);
        sun.apply(program);
        glUniform1i(glGetUniformLocation(program, "useTexture"), GL_FALSE);
        glUniformMatrix4fv(glGetUniformLocation(program, "VP"), 1, GL_FALSE, &vp[0][0]);
        for (const auto& chunk : chunks) {
            glBindVertexArray(chunk.vao);
            glDrawElements(GL_TRIANGLES, cells*cells*6, GL_UNSIGNED_SHORT, nullptr);
        }
        glBindVertexArray(0);
    }

    void cleanup() {
        for (auto& chunk : chunks) {
            glDeleteBuffers(1, &chunk.vbo);
            glDeleteVertexArrays(1, &chunk.vao);
        }
        glDeleteBuffers(1, &indices);
    }
};
