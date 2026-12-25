#pragma once
#include "skier_data.h"

// Uses the same position, colour and UV layout as box.vert.
struct Skier {
    GLuint vao, vbo, ebo, palette;
    glm::mat4 model;

    bool initialize(float floorY) {
        int w, h, channels;
        auto pixels = stbi_load_from_memory(skierData::palette, sizeof(skierData::palette),
                                             &w, &h, &channels, 4);
        if (!pixels) return false;
        glGenTextures(1, &palette);
        glBindTexture(GL_TEXTURE_2D, palette);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        stbi_image_free(pixels);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        glGenBuffers(1, &vbo);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(skierData::vertices), skierData::vertices, GL_STATIC_DRAW);
        glGenBuffers(1, &ebo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(skierData::indices), skierData::indices, GL_STATIC_DRAW);
        for (GLuint i = 0; i < 3; ++i) {
            glEnableVertexAttribArray(i);
            glVertexAttribPointer(i, i == 2 ? 2 : 3, GL_FLOAT, GL_FALSE,
                                  8*sizeof(float), reinterpret_cast<void*>(3*i*sizeof(float)));
        }
        // The GLB faces +Z, the initial camera sits on +X.
        model = glm::translate(glm::mat4(1.0f), glm::vec3(0, floorY, 0));
        model = glm::rotate(model, glm::radians(90.0f), glm::vec3(0,1,0));
        model = glm::scale(model, glm::vec3(65.0f));
        return true;
    }

    void render(const glm::mat4& vp, GLuint shader) {
        glUseProgram(shader);
        glm::mat4 mvp = vp * model;
        glUniformMatrix4fv(glGetUniformLocation(shader, "MVP"), 1, GL_FALSE, &mvp[0][0]);
        glUniform1i(glGetUniformLocation(shader, "useTexture"), GL_TRUE);
        glUniform1i(glGetUniformLocation(shader, "textureSampler"), 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, palette);
        glBindVertexArray(vao);
        glDrawElements(GL_TRIANGLES, sizeof(skierData::indices)/sizeof(unsigned), GL_UNSIGNED_INT, nullptr);
    }

    void cleanup() {
        glDeleteTextures(1, &palette);
        glDeleteBuffers(1, &vbo);
        glDeleteBuffers(1, &ebo);
        glDeleteVertexArrays(1, &vao);
    }
};
