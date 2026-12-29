#pragma once

#include <glad/gl.h>
#include <initializer_list>
#include <iostream>
#include <vector>

class Framebuffer {
    GLuint fbo = 0, depth = 0;
    int width = 0, height = 0;
    std::vector<GLenum> formats;
    std::vector<GLuint> colors;

    static void allocate(GLuint texture, GLenum format, int w, int h, bool isDepth) {
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 0, format, w, h, 0,
                     isDepth ? GL_DEPTH_COMPONENT : (format == GL_R16F ? GL_RED : GL_RGBA), GL_FLOAT, nullptr);
        const GLint filter = isDepth ? GL_NEAREST : GL_LINEAR;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }

public:
    Framebuffer() = default;
    Framebuffer(const Framebuffer&) = delete;
    Framebuffer& operator=(const Framebuffer&) = delete;

    bool initialize(std::initializer_list<GLenum> colorFormats, bool withDepth) {
        GLint maxDraw = 0, maxColor = 0;
        glGetIntegerv(GL_MAX_DRAW_BUFFERS, &maxDraw);
        glGetIntegerv(GL_MAX_COLOR_ATTACHMENTS, &maxColor);
        if (fbo || !colorFormats.size() || colorFormats.size() > size_t(maxDraw) ||
            colorFormats.size() > size_t(maxColor)) return false;
        formats = colorFormats;
        colors.resize(formats.size());
        glGenFramebuffers(1, &fbo);
        glGenTextures(GLsizei(colors.size()), colors.data());
        if (withDepth) glGenTextures(1, &depth);
        return true;
    }

    bool resize(int w, int h) {
        if (!fbo || w <= 0 || h <= 0) return false;
        if (w == width && h == height) return true;
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        std::vector<GLenum> outputs;
        for (size_t i = 0; i < colors.size(); ++i) {
            allocate(colors[i], formats[i], w, h, false);
            const GLenum attachment = GL_COLOR_ATTACHMENT0 + GLenum(i);
            glFramebufferTexture2D(GL_FRAMEBUFFER, attachment, GL_TEXTURE_2D, colors[i], 0);
            outputs.push_back(attachment);
        }
        glDrawBuffers(GLsizei(outputs.size()), outputs.data());
        if (depth) {
            allocate(depth, GL_DEPTH_COMPONENT24, w, h, true);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth, 0);
        }
        const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        glBindTexture(GL_TEXTURE_2D, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (status != GL_FRAMEBUFFER_COMPLETE) {
            std::cerr << "Incomplete framebuffer (" << status << ")\n";
            return false;
        }
        width = w;
        height = h;
        return true;
    }

    void bind() const {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, width, height);
    }

    GLuint colorTexture(size_t index = 0) const { return colors.at(index); }
    GLuint depthTexture() const { return depth; }

    void cleanup() {
        glDeleteTextures(GLsizei(colors.size()), colors.data());
        glDeleteTextures(1, &depth);
        glDeleteFramebuffers(1, &fbo);
        colors.clear();
        fbo = depth = 0;
        width = height = 0;
    }
};
