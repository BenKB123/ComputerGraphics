#pragma once

#include <render/framebuffer.h>
#include <render/shader.h>
#include <glm/glm.hpp>
#include <random>

class SSAO {
    Framebuffer raw, filtered;
    GLuint sampleProgram = 0, blurProgram = 0, noise = 0;

    static void bindTexture(int unit, GLuint texture) {
        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(GL_TEXTURE_2D, texture);
    }

public:
    bool initialize() {
        const char* vertex = "../lab2/shaders/postprocessing/fullscreen.vert";
        sampleProgram = LoadShadersFromFile(vertex, "../lab2/shaders/postprocessing/ssao.frag");
        blurProgram = LoadShadersFromFile(vertex, "../lab2/shaders/postprocessing/ssao_blur.frag");
        if (!sampleProgram || !blurProgram || !raw.initialize({GL_R16F},false) ||
            !filtered.initialize({GL_R16F},false)) return false;

        for (GLuint program : {sampleProgram,blurProgram}) {
            glUseProgram(program);
            glUniform1i(glGetUniformLocation(program,"sceneDepth"),0);
            glUniform1i(glGetUniformLocation(program,"normalMap"),1);
        }
        glUniform1i(glGetUniformLocation(blurProgram,"rawVisibility"),2);
        glUseProgram(sampleProgram);
        glUniform1i(glGetUniformLocation(sampleProgram,"rotationMap"),2);

        std::mt19937 generator(71);
        std::uniform_real_distribution<float> unit(0.f,1.f);
        constexpr int sampleCount = 12;
        glm::vec4 kernel[sampleCount];
        for (int i = 0; i < sampleCount; ++i) {
            float angle = 6.2831853f * unit(generator);
            float z = unit(generator);
            float r = std::sqrt(1.f-z*z);
            float t = (i+.5f)/sampleCount;
            kernel[i] = glm::vec4(r*std::cos(angle),r*std::sin(angle),z,0.f) * (.08f+.92f*t*t);
        }
        glUniform4fv(glGetUniformLocation(sampleProgram,"kernel[0]"),sampleCount,&kernel[0].x);
        float rotations[32];
        for (int i = 0; i < 16; ++i) {
            float angle = 6.2831853f * unit(generator);
            rotations[2*i] = std::cos(angle);
            rotations[2*i+1] = std::sin(angle);
        }
        glGenTextures(1,&noise);
        bindTexture(0,noise);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RG16F,4,4,0,GL_RG,GL_FLOAT,rotations);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        return true;
    }

    bool resize(int width, int height) {
        return raw.resize((width+1)/2,(height+1)/2) && filtered.resize(width,height);
    }

    // The presentation has fullscreen VAO and depth test disabled
    void render(const Framebuffer& scene, const glm::mat4& projection, const glm::mat4& view) {
        glm::mat4 inverse = glm::inverse(projection);
        raw.bind();
        glUseProgram(sampleProgram);
        glUniformMatrix4fv(glGetUniformLocation(sampleProgram,"projection"),1,GL_FALSE,&projection[0][0]);
        glUniformMatrix4fv(glGetUniformLocation(sampleProgram,"view"),1,GL_FALSE,&view[0][0]);
        glUniformMatrix4fv(glGetUniformLocation(sampleProgram,"inverseProjection"),1,GL_FALSE,&inverse[0][0]);
        bindTexture(0,scene.depthTexture());
        bindTexture(1,scene.colorTexture(1));
        bindTexture(2,noise);
        glDrawArrays(GL_TRIANGLE_STRIP,0,4);

        filtered.bind();
        glUseProgram(blurProgram);
        glUniformMatrix4fv(glGetUniformLocation(blurProgram,"inverseProjection"),1,GL_FALSE,&inverse[0][0]);
        bindTexture(2,raw.colorTexture());
        glDrawArrays(GL_TRIANGLE_STRIP,0,4);
        glActiveTexture(GL_TEXTURE0);
    }

    GLuint visibility() const { return filtered.colorTexture(); }

    void cleanup() {
        raw.cleanup();
        filtered.cleanup();
        glDeleteTextures(1,&noise);
        glDeleteProgram(sampleProgram);
        glDeleteProgram(blurProgram);
    }
};
