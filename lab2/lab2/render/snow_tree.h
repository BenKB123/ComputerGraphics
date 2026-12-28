#pragma once

#include <cstdint>

// All visible trees share one mesh and three material batches.
struct SnowTrees {
    struct Instance {
        glm::vec4 baseHeight;
        glm::vec2 rotation;
    };
    struct Tile {
        int x = 0, z = 0;
        bool loaded = false;
        std::vector<Instance> trees;
    };
    Tile tiles[Terrain::diameter * Terrain::diameter];
    std::vector<Instance> visible;
    GLuint instances = 0, colorProgram = 0;
    int centerX = 0, centerZ = 0;
    bool ready = false;

    // Fixed unsigned arithmetic keeps negative chunks and return visits reproducible.
    static uint32_t mixBits(uint32_t n) {
        n ^= n >> 16;
        n *= 0x7feb352du;
        n ^= n >> 15;
        n *= 0x846ca68bu;
        return n ^ (n >> 16);
    }

    struct Candidate { glm::vec2 point; uint32_t priority; };
    static constexpr int attempts = 4;
    static constexpr uint32_t densityDivisor = 100;
    static constexpr float spacing = 110.f;

    static Candidate candidate(int x, int z, int i) {
        const uint32_t seed = mixBits(uint32_t(x) * 73856093u ^ uint32_t(z) * 19349663u ^
                                      uint32_t(i + 1) * 83492791u);
        return {glm::vec2(float(x)*Terrain::size + float(mixBits(seed+1u) % Terrain::size),
                          float(z)*Terrain::size + float(mixBits(seed+2u) % Terrain::size)), seed};
    }

    static bool reserved(glm::vec2 p) {
        // Keep the first stretch of the run clear, including the camera at spawn.
        return (std::abs(p.x) < 140.f && p.y > -450.f && p.y < 1000.f) ||
               glm::distance(p, glm::vec2(-220,550)) < 185.f;
    }

    static bool keep(const Candidate& tree, int x, int z) {
        if (reserved(tree.point)) return false;
        // Check adjacent tiles too, independently of which ones are loaded first.
        for (int dz = -1; dz <= 1; ++dz)
            for (int dx = -1; dx <= 1; ++dx)
                for (int i = 0; i < attempts; ++i) {
                    const auto other = candidate(x+dx,z+dz,i);
                    if (other.priority <= tree.priority) continue;
                    const auto d = tree.point - other.point;
                    if (glm::dot(d,d) < spacing*spacing && !reserved(other.point)) return false;
                }
        return true;
    }

    static void populate(Tile& tile, int x, int z) {
        tile.loaded = true;
        tile.x = x;
        tile.z = z;
        tile.trees.clear();
        auto add = [&](float wx, float wz, float height, float angle) {
            // Sink the trunk slightly to meet sloped ground on both sides.
            const float y = getTerrainHeight(wx,wz) - .035f*height;
            tile.trees.push_back({glm::vec4(wx,y,wz,height), glm::vec2(std::cos(angle),std::sin(angle))});
        };
        if (x == int(std::floor(-220.f/Terrain::size)) && z == 550/Terrain::size)
            add(-220,550,228,0);
        for (int i = 0; i < attempts; ++i) {
            const auto c = candidate(x,z,i);
            // Retain a deterministic 1% of the original layout, preserving spacing.
            if (mixBits(c.priority + 5u) % densityDivisor != 0 || !keep(c,x,z)) continue;
            const float height = 135.f + float(mixBits(c.priority+3u) % 76u);
            const float angle = glm::radians(float(mixBits(c.priority+4u) % 360u));
            add(c.point.x,c.point.y,height,angle);
        }
    }

    void update(const Terrain& terrain) {
        if (ready && centerX == terrain.centerX && centerZ == terrain.centerZ) return;
        centerX = terrain.centerX;
        centerZ = terrain.centerZ;
        ready = true;
        for (const auto& chunk : terrain.chunks) {
            auto& tile = tiles[Terrain::slot(chunk.z)*Terrain::diameter + Terrain::slot(chunk.x)];
            if (!tile.loaded || tile.x != chunk.x || tile.z != chunk.z)
                populate(tile,chunk.x,chunk.z);
        }
    }

    // Cull independently for the camera and sun so offscreen trees still cast shadows.
    void selectVisible(const glm::mat4& vp) {
        const auto rows = glm::transpose(vp);
        glm::vec4 planes[6];
        for (int i = 0; i < 6; ++i) {
            auto p = rows[3] + (i % 2 ? -rows[i/2] : rows[i/2]);
            planes[i] = p / glm::length(glm::vec3(p));
        }
        visible.clear();
        for (const auto& tile : tiles) {
            for (const auto& tree : tile.trees) {
                const auto& b = tree.baseHeight;
                const glm::vec4 center(b.x,b.y + .5f*b.w,b.z,1);
                bool inside = true;
                for (const auto& plane : planes) {
                    if (glm::dot(plane,center) < -.75f*b.w) {
                        inside = false;
                        break;
                    }
                }
                if (inside) visible.push_back(tree);
            }
        }
    }

    struct Vertex { glm::vec3 position, normal; };
    struct Part { GLint first; GLsizei count; glm::vec3 color; };
    std::vector<Part> parts;
    GLuint vao = 0, vbo = 0, depthProgram = 0;

    bool initialize() {
        tinygltf::TinyGLTF loader;
        tinygltf::Model model;
        std::string error, warning;
        if (!loader.LoadBinaryFromFile(&model, &error, &warning, "../lab2/tree.glb")) {
            std::cerr << "Could not load tree.glb: " << error << std::endl;
            return false;
        }
        const auto& root = model.nodes.at(model.scenes.at(0).nodes.at(0));
        if (root.matrix.size() != 16) return false;
        const glm::mat4 transform(glm::make_mat4(root.matrix.data()));
        const glm::mat3 normals = glm::transpose(glm::inverse(glm::mat3(transform)));
        std::vector<Vertex> vertices;
        float low = 1e9f, high = -1e9f;

        // The three meshes share the same root and have identity local transforms.
        auto element = [&](const tinygltf::Accessor& a, size_t i) {
            const auto& view = model.bufferViews.at(a.bufferView);
            return model.buffers.at(view.buffer).data.data() + view.byteOffset +
                   a.byteOffset + i * a.ByteStride(view);
        };
        for (const auto& mesh : model.meshes) {
            for (const auto& primitive : mesh.primitives) {
                const auto& pos = model.accessors.at(primitive.attributes.at("POSITION"));
                const auto& norm = model.accessors.at(primitive.attributes.at("NORMAL"));
                const auto& idx = model.accessors.at(primitive.indices);
                if (idx.componentType != TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT ||
                    pos.componentType != GL_FLOAT || norm.componentType != GL_FLOAT) return false;
                const auto& color = model.materials.at(primitive.material).pbrMetallicRoughness.baseColorFactor;
                parts.push_back({GLint(vertices.size()), GLsizei(idx.count), glm::vec3(color[0],color[1],color[2])});
                for (size_t i = 0; i < idx.count; ++i) {
                    GLuint index;
                    memcpy(&index, element(idx,i), sizeof(index));
                    glm::vec3 p, n;
                    memcpy(&p, element(pos,index), 3*sizeof(float));
                    memcpy(&n, element(norm,index), 3*sizeof(float));
                    p = glm::vec3(transform * glm::vec4(p,1.f));
                    low = std::min(low,p.y);
                    high = std::max(high,p.y);
                    vertices.push_back({p,glm::normalize(normals*n)});
                }
            }
        }
        if (high <= low) return false;
        for (auto& v : vertices)
            v.position = (v.position - low*up) / (high-low);

        colorProgram = LoadShadersFromFile("../lab2/tree.vert", "../lab2/skier.frag");
        depthProgram = LoadShadersFromFile("../lab2/tree.vert", "../lab2/depth.frag");
        if (!colorProgram || !depthProgram) return false;
        glGenVertexArrays(1,&vao);
        glBindVertexArray(vao);
        glGenBuffers(1,&vbo);
        glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);
        glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),BUFFER_OFFSET(offsetof(Vertex,normal)));
        glGenBuffers(1,&instances);
        glBindBuffer(GL_ARRAY_BUFFER,instances);
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2,4,GL_FLOAT,GL_FALSE,sizeof(Instance),nullptr);
        glVertexAttribDivisor(2,1);
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3,2,GL_FLOAT,GL_FALSE,sizeof(Instance),BUFFER_OFFSET(offsetof(Instance,rotation)));
        glVertexAttribDivisor(3,1);
        glBindVertexArray(0);
        return true;
    }

    void draw(const glm::mat4& vp, const Sunlight* sun) {
        selectVisible(vp);
        if (visible.empty()) return;
        glBindBuffer(GL_ARRAY_BUFFER,instances);
        glBufferData(GL_ARRAY_BUFFER,visible.size()*sizeof(Instance),visible.data(),GL_STREAM_DRAW);
        const GLuint program = sun ? colorProgram : depthProgram;
        glUseProgram(program);
        glUniformMatrix4fv(glGetUniformLocation(program,"VP"),1,GL_FALSE,&vp[0][0]);
        if (sun) {
            sun->apply(program);
            glUniform1i(glGetUniformLocation(program,"useTexture"),GL_FALSE);
        }
        glDisable(GL_CULL_FACE);
        glBindVertexArray(vao);
        for (const auto& part : parts) {
            if (sun) glUniform3fv(glGetUniformLocation(program,"solidColor"),1,&part.color[0]);
            glDrawArraysInstanced(GL_TRIANGLES,part.first,part.count,GLsizei(visible.size()));
        }
        glBindVertexArray(0);
        glEnable(GL_CULL_FACE);
    }

    void cleanup() {
        glDeleteVertexArrays(1,&vao);
        glDeleteBuffers(1,&vbo);
        glDeleteBuffers(1,&instances);
        glDeleteProgram(colorProgram);
        glDeleteProgram(depthProgram);
    }
};
