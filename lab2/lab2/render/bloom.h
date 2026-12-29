#pragma once

#include <render/framebuffer.h>
#include <render/shader.h>

class Bloom {
    Framebuffer ping, pong;
    GLuint extract = 0, blur = 0;
    GLint horizontal = -1;
    static constexpr int iterations = 4;

    static void draw(const Framebuffer& target, GLuint source) {
        target.bind();
        glBindTexture(GL_TEXTURE_2D,source);
        glDrawArrays(GL_TRIANGLE_STRIP,0,4);
    }

public:
    bool initialize() {
        const char* vertex = "../lab2/shaders/postprocessing/fullscreen.vert";
        extract = LoadShadersFromFile(vertex,"../lab2/shaders/postprocessing/bloom_extract.frag");
        blur = LoadShadersFromFile(vertex,"../lab2/shaders/postprocessing/bloom_blur.frag");
        if (!extract || !blur || !ping.initialize({GL_RGBA16F},false) ||
            !pong.initialize({GL_RGBA16F},false)) return false;
        for (GLuint program : {extract,blur}) {
            glUseProgram(program);
            glUniform1i(glGetUniformLocation(program,"source"),0);
        }
        horizontal = glGetUniformLocation(blur,"horizontal");
        return true;
    }

    bool resize(int width, int height) {
        int w = (width+1)/2, h = (height+1)/2;
        return ping.resize(w,h) && pong.resize(w,h);
    }

    // Shares the fullscreen VAO and depth state with SSAO and presentation.
    void render(GLuint emission) const {
        glActiveTexture(GL_TEXTURE0);
        glUseProgram(extract);
        draw(ping,emission);
        glUseProgram(blur);
        for (int i = 0; i < iterations; ++i) {
            glUniform1i(horizontal,GL_TRUE);
            draw(pong,ping.colorTexture());
            glUniform1i(horizontal,GL_FALSE);
            draw(ping,pong.colorTexture());
        }
    }

    GLuint texture() const { return ping.colorTexture(); }

    void cleanup() {
        ping.cleanup();
        pong.cleanup();
        glDeleteProgram(extract);
        glDeleteProgram(blur);
    }
};
