#pragma once

// Convert the alpine cross atlas into OpenGL cube faces. The central column
// faces -X in this scene. Trim the dark border texel before seamless filtering.
static GLuint loadEnvironment(const char* path) {
    int w, h, channels;
    auto* pixels = stbi_load(path, &w, &h, &channels, 4);
    if (!pixels || w % 4 || h % 3 || w/4 != h/3 || w/4 <= 2) {
        stbi_image_free(pixels);
        std::cerr << "Expected a 4x3 sky atlas at " << path << std::endl;
        return 0;
    }
    const int tile = w/4, size = tile-2;
    const int columns[] = {3,1,1,1,2,0}; // +X, -X, +Y, -Y, +Z, -Z
    const int rows[] = {1,1,0,2,1,1};
    GLuint map;
    glGenTextures(1, &map);
    glBindTexture(GL_TEXTURE_CUBE_MAP, map);
    std::vector<unsigned char> face(size*size*4);
    for (int i = 0; i < 6; ++i) {
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                int u = x, v = y;
                if (i == 2) { u = y; v = size-1-x; }
                if (i == 3) { u = size-1-y; v = x; }
                int src = (rows[i]*tile + v + 1)*w + columns[i]*tile + u + 1;
                memcpy(&face[4*(y*size+x)], pixels + 4*src, 4);
            }
        }
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X+i,0,GL_RGBA8,size,size,0,
                     GL_RGBA,GL_UNSIGNED_BYTE,face.data());
    }
    stbi_image_free(pixels);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    for (GLenum axis : {GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T,GL_TEXTURE_WRAP_R})
        glTexParameteri(GL_TEXTURE_CUBE_MAP,axis,GL_CLAMP_TO_EDGE);
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
    return map;
}
