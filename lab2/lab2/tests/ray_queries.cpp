#include <render/shader.h>
#include <render/raytracing/ray_scene.h>
#include <GLFW/glfw3.h>

int main() {
    if (!glfwInit()) return 1;
    glfwWindowHint(GLFW_VISIBLE, GL_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* window = glfwCreateWindow(8, 8, "Ray tests", nullptr, nullptr);
    if (!window) return 1;
    glfwMakeContextCurrent(window);
    if (!gladLoadGL(glfwGetProcAddress)) return 1;

    GLuint terrain = LoadShadersFromFile("floor.vert", "terrain_ray.frag");
    GLuint queries = LoadShadersFromFile("shaders/postprocessing/fullscreen.vert", "tests/ray_queries.frag");
    if (!terrain || !queries) return 1;
    glUseProgram(queries);
    GLuint vao;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    RayScene scene;
    scene.initialize();
    auto check = [&](bool hit) {
        if (!scene.upload()) return false;
        scene.bind(queries);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        unsigned char pixel[4]{};
        glReadPixels(4,4,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel);
        int expected = hit ? 255 : 0;
        return glGetError() == GL_NO_ERROR && pixel[0] == expected &&
               pixel[1] == expected && pixel[2] == 0 && pixel[3] == 255;
    };
    bool empty = check(false);
    // An octahedron fills the centre but clips the old box corners.
    for (int i = 0; i < 3; ++i) {
        glm::vec3 point(0);
        point[i] = 1;
        scene.profiles[0].include(point);
        scene.profiles[0].include(-point);
    }
    scene.addRock({0,10,0}, glm::vec3(1), {1,0}, {0,1,0}, 0);
    scene.addRock({0,5,0}, glm::vec3(1), {0,1}, {1,0,0}, 0);
    bool populated = check(true);
    scene.cleanup();
    glDeleteVertexArrays(1, &vao);
    glDeleteProgram(queries);
    glDeleteProgram(terrain);
    glfwDestroyWindow(window);
    glfwTerminate();
    return empty && populated ? 0 : 1;
}
