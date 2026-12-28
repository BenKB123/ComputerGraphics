#pragma once

#include <cstdint>

// Trees and rocks share placement, culling and the instanced shader.
struct Scenery {
    static constexpr int rockCount = 5;
    static constexpr int kinds = rockCount + 1; // 0 = tree, 12345 = GLB rock meshes
    float heights[kinds] = {};
    float radii[kinds] = {};
    std::vector<GLuint> textures;
    struct Instance {
        glm::vec4 baseHeight;
        glm::vec2 rotation;
    };
    struct Placement { Instance instance; int kind; };
    struct Tile {
        int x = 0, z = 0;
        bool loaded = false;
        std::vector<Placement> objects;
    };
    Tile tiles[Terrain::diameter * Terrain::diameter];
    std::vector<Instance> visible[kinds];
    GLuint instances = 0, colorProgram = 0;
    int centerX = 0, centerZ = 0;
    bool ready = false;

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

        return glm::distance(p, lakeCenter) < lakeRadius + 110.f ||
               (std::abs(p.x) < 140.f && p.y > -450.f && p.y < 1000.f) ||
               glm::distance(p, glm::vec2(-220,550)) < 185.f;
    }

    static bool keep(const Candidate& tree, int x, int z) {
        if (reserved(tree.point)) return false;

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

    static int chooseKind(uint32_t priority) {

        const auto bucket = mixBits(priority + 5u) % (4u * densityDivisor);
        if (bucket % densityDivisor == 0) return 0;
        if (bucket < 2 * rockCount && bucket % 2 == 1) return int(bucket / 2) + 1;
        return -1;
    }

    void populate(Tile& tile, int x, int z) const {
        tile.loaded = true;
        tile.x = x;
        tile.z = z;
        tile.objects.clear();
        auto add = [&](int kind, float wx, float wz, float height, float angle) {
            const float embed = kind == 0 ? .035f : .22f;
            const float y = getTerrainHeight(wx,wz) - embed*height;
            Instance instance{glm::vec4(wx,y,wz,height), glm::vec2(std::cos(angle),std::sin(angle))};
            tile.objects.push_back({instance,kind});
        };
        if (x == int(std::floor(-220.f/Terrain::size)) && z == 550/Terrain::size)
            add(0,-220,550,228,0);
        for (int i = 0; i < attempts; ++i) {
            const auto c = candidate(x,z,i);
            const int kind = chooseKind(c.priority);
            if (kind < 0 || !keep(c,x,z)) continue;
            const auto scaleSeed = mixBits(c.priority+3u);
            const float height = kind == 0 ? 135.f + float(scaleSeed % 76u)
                : heights[kind] * 27.f * (.85f + .01f * float(scaleSeed % 31u));
            const float angle = glm::radians(float(mixBits(c.priority+4u) % 360u));
            add(kind,c.point.x,c.point.y,height,angle);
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

    // Cull  camera and sun seperately so offscreen trees cast shadows as well
    void selectVisible(const glm::mat4& vp) {
        const auto rows = glm::transpose(vp);
        glm::vec4 planes[6];
        for (int i = 0; i < 6; ++i) {
            auto p = rows[3] + (i % 2 ? -rows[i/2] : rows[i/2]);
            planes[i] = p / glm::length(glm::vec3(p));
        }
        for (auto& batch : visible) batch.clear();
        for (const auto& tile : tiles) {
            for (const auto& object : tile.objects) {
                const auto& b = object.instance.baseHeight;
                const glm::vec4 center(b.x,b.y + .5f*b.w,b.z,1);
                bool inside = true;
                for (const auto& plane : planes) {
                    if (glm::dot(plane,center) < -radii[object.kind]*b.w) {
                        inside = false;
                        break;
                    }
                }
                if (inside) visible[object.kind].push_back(object.instance);
            }
        }
    }

    struct Vertex { glm::vec3 position, normal; glm::vec2 uv; };
    struct Part { GLint first; GLsizei count; glm::vec3 color; int texture; };
    std::vector<Part> parts[kinds];
    GLuint vao = 0, vbo = 0, depthProgram = 0;


    bool appendNode(const tinygltf::Model& model, int nodeIndex, glm::mat4 transform,
                    bool rocks, std::vector<Vertex>& vertices) {
        const auto& node = model.nodes.at(nodeIndex);
        if (node.matrix.size() == 16)
            transform *= glm::mat4(glm::make_mat4(node.matrix.data()));
        for (int child : node.children)
            if (!appendNode(model,child,transform,rocks,vertices)) return false;
        if (node.mesh < 0) return true;
        const int kind = rocks ? node.mesh + 1 : 0;
        const glm::mat3 normals = glm::transpose(glm::inverse(glm::mat3(transform)));
        auto element = [&](const tinygltf::Accessor& a, size_t i) {
            const auto& view = model.bufferViews.at(a.bufferView);
            return model.buffers.at(view.buffer).data.data() + view.byteOffset +
                   a.byteOffset + i * a.ByteStride(view);
        };
        for (const auto& primitive : model.meshes.at(node.mesh).primitives) {
            const auto& pos = model.accessors.at(primitive.attributes.at("POSITION"));
            const auto& norm = model.accessors.at(primitive.attributes.at("NORMAL"));
            const auto& uv = model.accessors.at(primitive.attributes.at("TEXCOORD_0"));
            const auto& idx = model.accessors.at(primitive.indices);
            if (idx.componentType != GL_UNSIGNED_INT || uv.componentType != GL_FLOAT ||
                pos.componentType != GL_FLOAT || norm.componentType != GL_FLOAT) return false;
            const auto& material = model.materials.at(primitive.material).pbrMetallicRoughness;
            const auto& color = material.baseColorFactor;
            const int texture = material.baseColorTexture.index;
            const int source = texture < 0 ? -1 : model.textures.at(texture).source;
            parts[kind].push_back({GLint(vertices.size()), GLsizei(idx.count),
                                  glm::vec3(color[0],color[1],color[2]), source});
            for (size_t i = 0; i < idx.count; ++i) {
                GLuint index;
                memcpy(&index, element(idx,i), sizeof(index));
                glm::vec3 p, n;
                glm::vec2 texCoord;
                memcpy(&p, element(pos,index), 3*sizeof(float));
                memcpy(&n, element(norm,index), 3*sizeof(float));
                memcpy(&texCoord, element(uv,index), 2*sizeof(float));
                vertices.push_back({glm::vec3(transform * glm::vec4(p,1.f)),
                                    glm::normalize(normals*n), texCoord});
            }
        }
        return true;
    }

    bool initialize() {
        std::vector<Vertex> vertices;
        tinygltf::TinyGLTF loader;
        for (bool rocks : {false,true}) {
            tinygltf::Model model;
            std::string error, warning;
            const char* path = rocks ? "../lab2/rocks.glb" : "../lab2/tree.glb";
            if (!loader.LoadBinaryFromFile(&model,&error,&warning,path)) {
                std::cerr << "Could not load " << path << ": " << error << std::endl;
                return false;
            }
            if (rocks && model.meshes.size() != rockCount) return false;
            for (int root : model.scenes.at(0).nodes)
                if (!appendNode(model,root,glm::mat4(1.f),rocks,vertices)) return false;

            if (!rocks) continue;
            textures.resize(model.images.size());
            glGenTextures(GLsizei(textures.size()),textures.data());
            for (size_t i = 0; i < textures.size(); ++i) {
                const auto& image = model.images[i];
                if (image.component != 4 || image.bits != 8 || image.image.empty()) return false;
                glBindTexture(GL_TEXTURE_2D,textures[i]);
                glTexImage2D(GL_TEXTURE_2D,0,GL_SRGB8,image.width,image.height,0,
                             GL_RGBA,GL_UNSIGNED_BYTE,image.image.data());
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
                glGenerateMipmap(GL_TEXTURE_2D);
            }
        }


        for (int kind = 0; kind < kinds; ++kind) {
            glm::vec3 low(1e9f), high(-1e9f);
            for (const auto& part : parts[kind])
                for (int i = part.first; i < part.first + part.count; ++i) {
                    low = glm::min(low,vertices[i].position);
                    high = glm::max(high,vertices[i].position);
                }
            heights[kind] = high.y - low.y;
            if (heights[kind] <= 0.f) return false;
            glm::vec3 base = kind == 0 ? glm::vec3(0) : .5f*(low+high);
            base.y = low.y;
            for (const auto& part : parts[kind])
                for (int i = part.first; i < part.first + part.count; ++i) {
                    auto& p = vertices[i].position;
                    p = (p-base)/heights[kind];
                    radii[kind] = std::max(radii[kind],glm::length(p-.5f*up));
                }
        }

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
        glEnableVertexAttribArray(4);
        glVertexAttribPointer(4,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),BUFFER_OFFSET(offsetof(Vertex,uv)));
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
        const GLuint program = sun ? colorProgram : depthProgram;
        glUseProgram(program);
        glUniformMatrix4fv(glGetUniformLocation(program,"VP"),1,GL_FALSE,&vp[0][0]);
        if (sun) {
            sun->apply(program);
            glActiveTexture(GL_TEXTURE0);
            glUniform1i(glGetUniformLocation(program,"textureSampler"),0);
        }
        glDisable(GL_CULL_FACE);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER,instances);
        for (int kind = 0; kind < kinds; ++kind) {
            const auto& batch = visible[kind];
            if (batch.empty()) continue;
            glBufferData(GL_ARRAY_BUFFER,batch.size()*sizeof(Instance),batch.data(),GL_STREAM_DRAW);
            for (const auto& part : parts[kind]) {
                if (sun) {
                    glUniform1i(glGetUniformLocation(program,"useTexture"),part.texture >= 0);
                    if (part.texture >= 0) glBindTexture(GL_TEXTURE_2D,textures.at(part.texture));
                    else glUniform3fv(glGetUniformLocation(program,"solidColor"),1,&part.color[0]);
                }
                glDrawArraysInstanced(GL_TRIANGLES,part.first,part.count,GLsizei(batch.size()));
            }
        }
        glBindVertexArray(0);
        glEnable(GL_CULL_FACE);
    }

    void cleanup() {
        glDeleteTextures(GLsizei(textures.size()),textures.data());
        glDeleteVertexArrays(1,&vao);
        glDeleteBuffers(1,&vbo);
        glDeleteBuffers(1,&instances);
        glDeleteProgram(colorProgram);
        glDeleteProgram(depthProgram);
    }
};
