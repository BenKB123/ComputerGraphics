#pragma once

#include <cstdint>
#include <render/raytracing/ray_scene.h>

// Static models share placement, culling and the instanced shader.
struct Scenery {
    static constexpr int rockCount = RayScene::rockCount;
    RockProfile profiles[rockCount];
    static constexpr int hut = rockCount + 1;
    static constexpr int snowman = hut + 1;
    static constexpr int kinds = snowman + 1;
    RayScene::SnowmanModel snowmanModel;
    static constexpr float hutScale = 65.f; // Same world units per metre as the skier.
    static glm::vec2 hutSite() {

        return lakeCenter + glm::vec2(0, lakeRadius + 3.31f*hutScale);
    }
    float heights[kinds] = {};
    float radii[kinds] = {};
    glm::vec3 halfExtents[kinds];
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

        return glm::distance(p, hutSite()) < 495.f ||
               glm::distance(p, lakeCenter) < lakeRadius + 110.f ||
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
        // Two of 400 buckets (10 and 210) give half the tree spawn rate.
        if (bucket % (2u * densityDivisor) == 2u * rockCount) return snowman;
        return -1;
    }

    void populate(Tile& tile, int x, int z) const {
        tile.loaded = true;
        tile.x = x;
        tile.z = z;
        tile.objects.clear();
        auto add = [&](int kind, float wx, float wz, float height, float angle) {
            const float embed = kind == snowman ? .025f : kind == 0 ? .035f : .22f;
            const float y = getTerrainHeight(wx,wz) - embed*height;
            Instance instance{glm::vec4(wx,y,wz,height), glm::vec2(std::cos(angle),std::sin(angle))};
            tile.objects.push_back({instance,kind});
        };
        if (x == int(std::floor(-220.f/Terrain::size)) && z == 550/Terrain::size)
            add(0,-220,550,228,0);
        const auto site = hutSite();
        if (x == int(std::floor(site.x/Terrain::size)) && z == int(std::floor(site.y/Terrain::size))) {
            const float floor = getTerrainHeight(site.x, site.y);
            // Rotate the model 180 degrees so the entrance faces the starting route.
            Instance cabin{glm::vec4(site.x, floor, site.y, heights[hut]*hutScale), glm::vec2(-1,0)};
            tile.objects.push_back({cabin,hut});
        }
        for (int i = 0; i < attempts; ++i) {
            const auto c = candidate(x,z,i);
            const int kind = chooseKind(c.priority);
            if (kind < 0 || !keep(c,x,z)) continue;
            const auto scaleSeed = mixBits(c.priority+3u);
            const float height = kind == 0 ? 135.f + float(scaleSeed % 76u)
                : kind == snowman ? 105.f + float(scaleSeed % 36u)
                : heights[kind] * 27.f * (.85f + .01f * float(scaleSeed % 31u));
            const float angle = glm::radians(float(mixBits(c.priority+4u) % 360u));
            add(kind,c.point.x,c.point.y,height,angle);
        }
    }

    bool update(const Terrain& terrain) {
        if (ready && centerX == terrain.centerX && centerZ == terrain.centerZ) return false;
        centerX = terrain.centerX;
        centerZ = terrain.centerZ;
        ready = true;
        for (const auto& chunk : terrain.chunks) {
            auto& tile = tiles[Terrain::slot(chunk.z)*Terrain::diameter + Terrain::slot(chunk.x)];
            if (!tile.loaded || tile.x != chunk.x || tile.z != chunk.z)
                populate(tile,chunk.x,chunk.z);
        }
        return true;
    }

    bool uploadRayScene(RayScene& scene) const {
        // Use all resident placements, including objects outside the camera frustum.
        scene.clear();
        for (int i = 0; i < rockCount; ++i) scene.profiles[i] = profiles[i];
        for (const auto& tile : tiles) {
            for (const auto& object : tile.objects) {
                const auto& b = object.instance.baseHeight;
                const int kind = object.kind;
                if (kind == 0) {

                    scene.addTree(glm::vec3(b), b.w, parts[0][0].color,
                                  parts[0][1].color, parts[0][2].color);
                } else if (kind == snowman) {
                    scene.addSnowman(glm::vec3(b), b.w, object.instance.rotation, snowmanModel);
                } else if (kind == hut) {
                    scene.addHut(glm::vec3(b), b.w / heights[hut], hutColors);
                } else {
                    scene.addRock(glm::vec3(b), b.w * halfExtents[kind],
                                  object.instance.rotation, parts[kind].front().color, kind-1);
                }
            }
        }
        return scene.upload();
    }

    // Cull camera and sun separately so offscreen trees cast shadows as well.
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

    RayScene::HutColors hutColors;
    struct Vertex { glm::vec3 position, normal; glm::vec2 uv; };
    struct Part { GLint first; GLsizei count; glm::vec3 color; int texture; float emission; std::string name; };
    std::vector<Part> parts[kinds];
    GLuint vao = 0, vbo = 0, depthProgram = 0;


    bool appendNode(const tinygltf::Model& model, int nodeIndex, glm::mat4 transform,
                    int asset, int textureBase, std::vector<Vertex>& vertices) {
        const auto& node = model.nodes.at(nodeIndex);
        if (node.matrix.size() == 16)
            transform *= glm::mat4(glm::make_mat4(node.matrix.data()));
        for (int child : node.children)
            if (!appendNode(model,child,transform,asset,textureBase,vertices)) return false;
        if (node.mesh < 0) return true;
        const int kind = asset == 1 ? node.mesh + 1 : asset;
        const glm::mat3 normals = glm::transpose(glm::inverse(glm::mat3(transform)));
        auto element = [&](const tinygltf::Accessor& a, size_t i) {
            const auto& view = model.bufferViews.at(a.bufferView);
            return model.buffers.at(view.buffer).data.data() + view.byteOffset +
                   a.byteOffset + i * a.ByteStride(view);
        };
        for (const auto& primitive : model.meshes.at(node.mesh).primitives) {
            const auto& pos = model.accessors.at(primitive.attributes.at("POSITION"));
            const auto& norm = model.accessors.at(primitive.attributes.at("NORMAL"));
            const auto attr = primitive.attributes.find("TEXCOORD_0");
            const auto* uv = attr == primitive.attributes.end() ? nullptr : &model.accessors.at(attr->second);
            const auto& idx = model.accessors.at(primitive.indices);
            if (idx.componentType != GL_UNSIGNED_INT || (uv && uv->componentType != GL_FLOAT) ||
                pos.componentType != GL_FLOAT || norm.componentType != GL_FLOAT) return false;
            const auto& material = model.materials.at(primitive.material).pbrMetallicRoughness;
            const auto& color = material.baseColorFactor;
            const int texture = material.baseColorTexture.index;
            const int source = texture < 0 ? -1 : model.textures.at(texture).source;
            glm::vec3 tint(color[0],color[1],color[2]);
            float emission = 0.f;
            const auto& mat = model.materials[primitive.material];
            if (kind == hut && mat.name == "mWindowGlass") {
                const auto& e = mat.emissiveFactor;
                tint = hutColors.glass = glm::vec3(e[0], e[1], e[2]);
                emission = hutColors.windowStrength;
            }
            parts[kind].push_back({GLint(vertices.size()), GLsizei(idx.count), tint,
                                   source < 0 ? -1 : textureBase + source, emission, model.meshes.at(node.mesh).name});
            for (size_t i = 0; i < idx.count; ++i) {
                GLuint index;
                memcpy(&index, element(idx,i), sizeof(index));
                glm::vec3 p, n;
                glm::vec2 texCoord;
                memcpy(&p, element(pos,index), 3*sizeof(float));
                memcpy(&n, element(norm,index), 3*sizeof(float));
                texCoord = glm::vec2(0);
                if (uv) memcpy(&texCoord, element(*uv,index), 2*sizeof(float));
                vertices.push_back({glm::vec3(transform * glm::vec4(p,1.f)),
                                    glm::normalize(normals*n), texCoord});
            }
        }
        return true;
    }

    bool initialize() {
        std::vector<Vertex> vertices;
        tinygltf::TinyGLTF loader;
        for (int asset : {0,1,hut,snowman}) {
            tinygltf::Model model;
            std::string error, warning;
            const int textureBase = int(textures.size());
            const char* path = asset == snowman ? "../lab2/snowman.glb" :
                               asset == hut ? "../lab2/snowy_wooden_hut.glb" :
                               asset == 1 ? "../lab2/rocks.glb" : "../lab2/tree.glb";
            if (!loader.LoadBinaryFromFile(&model,&error,&warning,path)) {
                std::cerr << "Could not load " << path << ": " << error << std::endl;
                return false;
            }
            if (asset == 1 && model.meshes.size() != rockCount) return false;
            for (int root : model.scenes.at(0).nodes)
                if (!appendNode(model,root,glm::mat4(1.f),asset,textureBase,vertices)) return false;

            if (model.images.empty()) continue;
            textures.resize(textureBase + model.images.size(),0);
            for (const auto& mat : model.materials) {
                const int tex = mat.pbrMetallicRoughness.baseColorTexture.index;
                if (tex < 0) continue;
                const int i = model.textures.at(tex).source;
                GLuint& id = textures.at(textureBase+i);
                if (id) continue;
                const auto& image = model.images.at(i);
                if (image.component != 4 || image.bits != 8 || image.image.empty()) return false;
                glGenTextures(1,&id);
                glBindTexture(GL_TEXTURE_2D,id);
                glTexImage2D(GL_TEXTURE_2D,0,GL_SRGB8,image.width,image.height,0,
                             GL_RGBA,GL_UNSIGNED_BYTE,image.image.data());
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
                glGenerateMipmap(GL_TEXTURE_2D);
                // Sample the colour map on a grid for the untextured ray primitives.
                glm::vec3 sum(0);
                int samples = 0;
                for (int y = 0; y < image.height; y += std::max(1,image.height/128))
                    for (int x = 0; x < image.width; x += std::max(1,image.width/128)) {
                        for (int c = 0; c < 3; ++c) {
                            float v = image.image[4*(y*image.width+x)+c]/255.f;
                            sum[c] += v <= .04045f ? v/12.92f : std::pow((v+.055f)/1.055f,2.4f);
                        }
                        ++samples;
                    }
                glm::vec3 average = sum / float(samples);
                if (asset == hut) {
                    if (mat.name == "mBrick") hutColors.brick = average;
                    if (mat.name == "mDoor") hutColors.door = average;
                    if (mat.name == "mWood") hutColors.wood = average;
                    if (mat.name == "mLogSide") hutColors.log = average;
                } else {
                    for (int k = 1; k <= rockCount; ++k)
                        for (auto& part : parts[k])
                            if (part.texture == textureBase+i) part.color *= average;
                }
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
            if (kind == 0 && parts[0].size() < 3) return false;
            halfExtents[kind] = .5f * (high-low) / heights[kind];
            glm::vec3 base = kind == 0 ? glm::vec3(0) : .5f*(low+high);
            base.y = low.y;
            if (kind == hut) base = glm::vec3(0); // KeepGLB floor origin and buried tree base
            for (const auto& part : parts[kind])
                for (int i = part.first; i < part.first + part.count; ++i) {
                    auto& p = vertices[i].position;
                    p = (p-base)/heights[kind];
                    if (kind > 0 && kind <= rockCount)
                        profiles[kind-1].include((p-glm::vec3(0,.5f,0))/halfExtents[kind]);
                    radii[kind] = std::max(radii[kind],glm::length(p-.5f*up));
                }
        }

        for (const auto& part : parts[snowman]) {
            glm::vec3 low(1e9f), high(-1e9f);
            for (int i = part.first; i < part.first + part.count; ++i) {
                low = glm::min(low,vertices[i].position);
                high = glm::max(high,vertices[i].position);
            }
            snowmanModel.fit(part.name,low,high,part.color);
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
                    glUniform1f(glGetUniformLocation(program,"emissionStrength"),part.emission);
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
