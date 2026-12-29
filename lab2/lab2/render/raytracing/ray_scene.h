#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>


// Ten diagonal slabs plus the three box axes give up to 26 flat faces.
// Fit once in unit-box coordinates so all sizes and rotations share the fit.
struct RockProfile {
    static constexpr int axes = 10;
    glm::vec2 limits[axes] = {};

    void include(glm::vec3 point) {
        // Match rockAxis in intersections.glsl.
        const glm::vec3 directions[axes] = {
            {1,1,0},{1,-1,0},{1,0,1},{1,0,-1},{0,1,1},{0,1,-1},
            {1,1,1},{1,1,-1},{1,-1,1},{1,-1,-1}
        };
        for (int i = 0; i < axes; ++i) {
            float d = glm::dot(point, directions[i]);
            limits[i].x = std::min(limits[i].x, d);
            limits[i].y = std::max(limits[i].y, d);
        }
    }
};

class RayScene {
    enum Kind { Box = 2, Cylinder = 3, Cone = 4, Rock = 6 };
    std::vector<glm::vec4> bounds, primitives;
    GLuint buffer = 0, texture = 0;
    GLint capacity = 0;

    void object(glm::vec3 center, glm::vec3 extent, int count) {
        bounds.emplace_back(center, float(primitives.size()/4));

        bounds.emplace_back(extent + glm::vec3(.005f), float(count));
    }

    void primitive(Kind kind, glm::vec3 center, glm::vec3 dimensions,
                   glm::vec3 color, glm::vec4 rotation = glm::vec4(0,0,0,1), int profile = 0) {
        primitives.emplace_back(center, float(kind));
        primitives.emplace_back(dimensions, float(profile));
        primitives.push_back(rotation); 
        primitives.emplace_back(color, 1.f);
    }

public:
    static constexpr int rockCount = 5;
    RockProfile profiles[rockCount];
    RayScene() = default;
    RayScene(const RayScene&) = delete;
    RayScene& operator=(const RayScene&) = delete;

    void initialize() {
        glGetIntegerv(GL_MAX_TEXTURE_BUFFER_SIZE, &capacity);
        glGenBuffers(1, &buffer);
        glGenTextures(1, &texture);
    }

    void clear() {
        bounds.clear();
        primitives.clear();
    }

    void addTree(glm::vec3 base, float height, glm::vec3 trunk, glm::vec3 needles, glm::vec3 snow) {
        const glm::vec3 axis(0,height,0);
        // Normalized lower edges measured from tree.glb. Each snow layer
        // starts just above its green skirt, leaving the underside visible.
        struct Tier { float bottom, radius, tip; };
        static constexpr Tier tiers[] = {
            {.17f,.48f,.52f}, {.34f,.41f,.65f}, {.49f,.33f,.78f},
            {.64f,.28f,.87f}, {.75f,.19f,.94f}, {.85f,.11f,1.f}
        };
        object(base + .5f*axis, height*glm::vec3(.48f,.5f,.48f),
               1 + 2 * int(sizeof(tiers)/sizeof(tiers[0])));
        primitive(Cylinder, base + .10f*axis, height*glm::vec3(.048f,.10f,0), trunk);
        auto layer = [&](float bottom, float tip, float radius, glm::vec3 color) {
            primitive(Cone, base + (.5f*(bottom+tip))*axis,
                      height*glm::vec3(radius,.5f*(tip-bottom),0), color);
        };
        for (const Tier& t : tiers) {
            layer(t.bottom, t.tip-.035f, t.radius, needles);
            layer(t.bottom+.08f*t.radius, t.tip, .95f*t.radius, snow);
        }
    }

    void addRock(glm::vec3 base, glm::vec3 extent, glm::vec2 yaw, glm::vec3 color, int profile) {
        const glm::vec3 center = base + glm::vec3(0,extent.y,0);
        const auto cs = glm::abs(yaw);
        object(center, glm::vec3(cs.x*extent.x + cs.y*extent.z, extent.y,
                                 cs.y*extent.x + cs.x*extent.z), 1);
        const float halfAngle = .5f * std::atan2(yaw.y,yaw.x);
        primitive(Rock, center, extent, color, glm::vec4(0,std::sin(halfAngle),0,std::cos(halfAngle)), profile);
    }

    struct HutColors {
        glm::vec3 log{.24f,.11f,.05f}, wood{.12f,.06f,.03f}, brick{.3f,.1f,.06f};
        glm::vec3 door{.2f,.09f,.04f}, glass{1.f,.525f,.064f}, snow{.8f};
    };

    // Dimensions in snowy_wooden_hut.glb floor coordinates. The entrance faces -Z
    // after the same half-turn used for the raster instance.
    void addHut(glm::vec3 floor, float scale, const HutColors& c) {
        const size_t first = primitives.size();
        object(floor + scale*glm::vec3(0,3,0), scale*glm::vec3(4.5f,3.55f,4.3f), 0);
        auto point = [&](float x, float y, float z) {
            return floor + scale*glm::vec3(-x,y,-z);
        };
        auto box = [&](glm::vec3 center, glm::vec3 half, glm::vec3 color, float pitch = 0.f) {
            primitive(Box, center, scale*half, color,
                      glm::vec4(std::sin(pitch*.5f),0,0,std::cos(pitch*.5f)));
        };
        const float q = std::sqrt(.5f);
        for (float side : {-1.f,1.f}) {
            for (int row = 0; row < 5; ++row) {
                primitive(Cylinder, point(0,.15f+.73f*row,side*2.6f),
                          scale*glm::vec3(.39f,3.25f,0), c.log, glm::vec4(0,0,q,q));
            }
            // Shorter logs close the gables under the two pitched roof panels.
            for (int row = 0; row < 7; ++row) {
                float length = row < 4 ? 3.25f : 2.55f-.58f*(row-4);
                primitive(Cylinder, point(side*2.63f,.36f+.74f*row,0),
                          scale*glm::vec3(.39f,length,0), c.log, glm::vec4(q,0,0,q));
            }
            box(point(0,4.2f,side*1.86f), {3.75f,.15f,2.36f}, c.wood, -side*.65f);
            box(point(0,4.49f,side*2.f), {4.12f,.32f,2.58f}, c.snow, -side*.65f);
        }
        box(point(0,5.05f,-1.84f), {.43f,1.14f,.43f}, c.brick);
        box(point(0,1.35f,3.06f), {.81f,1.41f,.15f}, c.wood);
        box(point(0,1.35f,3.22f), {.54f,1.14f,.05f}, c.door);
        box(point(3.04f,2.33f,0), {.16f,.91f,.82f}, c.wood);
        box(point(3.21f,2.33f,0), {.025f,.71f,.62f}, c.glass);
        box(point(3.18f,3.28f,0), {.38f,.17f,.85f}, c.snow);
        bounds.back().w = float((primitives.size()-first)/4);
    }

    bool upload() const {
        static_assert(sizeof(glm::vec4) == 4*sizeof(float), "Expected packed RGBA texels");
        const size_t texels = bounds.size() + primitives.size();
        if (texels > size_t(capacity)) {
            std::cerr << "Ray scene exceeds texture buffer capacity: " << texels << " texels\n";
            return false;
        }
        glBindBuffer(GL_TEXTURE_BUFFER, buffer);
        glBufferData(GL_TEXTURE_BUFFER, (texels ? texels : 1)*sizeof(glm::vec4), nullptr, GL_STATIC_DRAW);
        if (texels) {
            const GLsizeiptr headerBytes = bounds.size()*sizeof(glm::vec4);
            glBufferSubData(GL_TEXTURE_BUFFER, 0, headerBytes, bounds.data());
            glBufferSubData(GL_TEXTURE_BUFFER, headerBytes, primitives.size()*sizeof(glm::vec4), primitives.data());
        }
        glBindTexture(GL_TEXTURE_BUFFER, texture);
        glTexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, buffer);
        glBindTexture(GL_TEXTURE_BUFFER, 0);
        glBindBuffer(GL_TEXTURE_BUFFER, 0);
        return true;
    }

    void bind(GLuint program) const {
        static_assert(sizeof(profiles) == 2*sizeof(float)*rockCount*RockProfile::axes, "Packed rock limits");
        glUniform2fv(glGetUniformLocation(program, "rockLimits[0]"), rockCount*RockProfile::axes,
                     &profiles[0].limits[0].x);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_BUFFER, texture);
        glUniform1i(glGetUniformLocation(program, "raySceneData"), 2);
        glUniform1i(glGetUniformLocation(program, "rayObjectCount"), GLint(bounds.size()/2));
        glActiveTexture(GL_TEXTURE0);
    }

    void cleanup() {
        glDeleteTextures(1, &texture);
        glDeleteBuffers(1, &buffer);
    }
};
