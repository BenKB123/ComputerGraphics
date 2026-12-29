#pragma once

class LakeReflections {
    bool enabled = false;
    GLuint program = 0;
    RayScene rays;
    bool dirty = true;
    Sunlight animatedSun;

    void fallback() {
        std::cerr << "Ray tracing unavailable. Returning to raster mode.\n";
        enabled = false;
    }

public:
    bool isEnabled() const { return enabled; }
    void toggle() { enabled = !enabled; }

    const Sunlight& skierShadowPass(const Sunlight& sun, glm::vec3 focus) {
        animatedSun.azimuth = sun.azimuth;
        animatedSun.beginDepthPass(focus);
        return animatedSun;
    }

    const char* name() const {
        return enabled ? "Fresnel ice + soft shadows + bloom" : "Raster";
    }

    void update(bool changed, const Scenery& scenery) {
        dirty |= changed;
        if (!enabled) return;
        if (!program) {
            program = LoadShadersFromFile("../lab2/floor.vert", "../lab2/terrain_ray.frag");
            if (!program) return fallback();
            rays.initialize();
        }
        if (!animatedSun.framebuffer && !animatedSun.initialize()) {
            animatedSun.cleanup();
            animatedSun.framebuffer = animatedSun.depthTexture = 0;
            return fallback();
        }
        if (dirty) {
            if (!scenery.uploadRayScene(rays)) return fallback();
            dirty = false;
        }
    }

    GLuint prepare(GLuint raster, GLuint environment, const glm::vec3& eye) const {
        if (!enabled) return raster;
        glUseProgram(program);
        rays.bind(program);
        glUniform3fv(glGetUniformLocation(program, "cameraPosition"), 1, &eye[0]);
        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, animatedSun.depthTexture);
        glUniform1i(glGetUniformLocation(program, "skierShadowMap"), 4);
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_CUBE_MAP, environment);
        glUniform1i(glGetUniformLocation(program, "environmentMap"), 3);
        glActiveTexture(GL_TEXTURE0);
        return program;
    }

    void cleanup() {
        if (animatedSun.framebuffer) animatedSun.cleanup();
        if (program) {
            rays.cleanup();
            glDeleteProgram(program);
        }
    }
};
