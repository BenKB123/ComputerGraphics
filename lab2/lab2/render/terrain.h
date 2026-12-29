#pragma once
#include <render/raytracing/ray_scene.h>

// World units: one ski is about 120 units long. Keep curvature gentle over its length.
inline float getProceduralHeight(float x, float z) {
    return 74.f * std::sin(.0015f * x)
         + 96.f * std::cos(.001f * z)
         - 38.f * std::sin(.00125f * (x + z));
}

// Distances in world units from the spawn point at (0, 0).
constexpr float startingAreaRadius = 3000.f;
constexpr float transitionWidth = 2000.f;

// World-space XZ coordinates shared by the snow shader and scenery placement.
const glm::vec2 lakeCenter(0.f, 1900.f);
constexpr float lakeRadius = 550.f;

inline float getStartingAreaHeight(float /*x*/, float /*z*/) {
    return 0.f;
}

inline float getTerrainHeight(float x, float z) {
    const float distance = std::sqrt(x*x + z*z);
    const float outerRadius = startingAreaRadius + transitionWidth;
    if (distance <= startingAreaRadius) return getStartingAreaHeight(x, z);
    if (distance >= outerRadius) return getProceduralHeight(x, z);

    // Smoothstep has zero slope at both ends, keeping the join smooth.
    const float blend = glm::smoothstep(startingAreaRadius, outerRadius, distance);
    return glm::mix(getStartingAreaHeight(x, z), getProceduralHeight(x, z), blend);
}

inline glm::vec3 terrainNormal(float x, float z) {
    // Sample the combined surface so lighting and ski alignment follow edits to either zone.
    constexpr float h = 1.f;
    const float dx = getTerrainHeight(x+h, z) - getTerrainHeight(x-h, z);
    const float dz = getTerrainHeight(x, z+h) - getTerrainHeight(x, z-h);
    return glm::normalize(glm::vec3(-dx, 2.f*h, -dz));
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
    static constexpr int cells = 18, step = 16, size = cells * step;
    static constexpr int radius = 16, diameter = radius * 2 + 1;
    struct Vertex { glm::vec3 position, normal; };
    struct Chunk {
        GLuint vao = 0, vbo = 0;
        int x = 0, z = 0;
        glm::vec3 center;
        float boundRadius = 0.f;
        bool loaded = false;
    };
    Chunk chunks[diameter * diameter];
    GLuint indices = 0, snowTexture = 0;
    int centerX = 0, centerZ = 0;
    bool ready = false;

    void initialize(const char* texturePath) {
        // All chunks share one sRGB texture, decoded to linear colour for lighting.
        int width, height, channels;
        auto* pixels = stbi_load(texturePath, &width, &height, &channels, STBI_rgb_alpha);
        if (pixels) {
            glGenTextures(1, &snowTexture);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, snowTexture);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
            stbi_image_free(pixels);
            glGenerateMipmap(GL_TEXTURE_2D);
        } else {
            std::cerr << "Using plain snow. Could not load " << texturePath << std::endl;
        }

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
                float low = 1e9f, high = -1e9f;
                for (int j = 0; j <= cells; ++j) {
                    for (int i = 0; i <= cells; ++i) {
                        const float wx = float(x*size + i*step), wz = float(z*size + j*step);
                        const float y = getTerrainHeight(wx,wz);
                        low = std::min(low,y);
                        high = std::max(high,y);
                        vertices.push_back({{wx,y,wz},terrainNormal(wx,wz)});
                    }
                }
                chunk.center = glm::vec3((x+.5f)*size,(low+high)*.5f,(z+.5f)*size);
                chunk.boundRadius = glm::length(glm::vec3(size,high-low,size))*.5f + .1f;
                glBindBuffer(GL_ARRAY_BUFFER, chunk.vbo);
                glBufferData(GL_ARRAY_BUFFER, vertices.size()*sizeof(Vertex), vertices.data(), GL_DYNAMIC_DRAW);
            }
        }
    }

    void render(const glm::mat4& vp, const Sunlight& sun, GLuint program) const {
        glUseProgram(program);
        sun.apply(program);
        glUniform3f(glGetUniformLocation(program, "lake"), lakeCenter.x, lakeCenter.y, lakeRadius);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, snowTexture);
        glUniform1i(glGetUniformLocation(program, "textureSampler"), 0);
        glUniform1i(glGetUniformLocation(program, "useTexture"), snowTexture != 0);
        glUniformMatrix4fv(glGetUniformLocation(program, "VP"), 1, GL_FALSE, &vp[0][0]);
        // Keep chunks resident for scenery and reflections, cull only camera draws.
        const auto rows = glm::transpose(vp);
        glm::vec4 planes[6];
        for (int i = 0; i < 6; ++i) {
            glm::vec4 p = rows[3] + (i % 2 ? -rows[i/2] : rows[i/2]);
            planes[i] = p / glm::length(glm::vec3(p));
        }
        for (const auto& chunk : chunks) {
            bool visible = true;
            for (const auto& plane : planes) {
                if (glm::dot(plane,glm::vec4(chunk.center,1)) < -chunk.boundRadius) {
                    visible = false;
                    break;
                }
            }
            if (!visible) continue;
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
        glDeleteTextures(1, &snowTexture);
        glDeleteBuffers(1, &indices);
    }
};
