#pragma once

// Geometry in the skier's bind pose. Each vertex follows exactly one boot.
struct Skis {
    GLuint vao = 0, buffer = 0, palette = 0;
    GLsizei count = 0;
    static constexpr float lift = 0.036f;

    struct Contact { glm::vec3 point; size_t joint; };
    std::vector<Contact> contacts;

    void initialize(const tinygltf::Model& model) {
        struct Vertex {
            glm::vec3 position, normal;
            glm::vec2 uv;
            float joint;
        };
        std::vector<Vertex> vertices;
        enum Paint { graphite, red, white, steel };
        const unsigned char colors[][4] = {
            {22, 32, 49, 255}, {240, 45, 28, 255},
            {248, 248, 244, 255}, {134, 151, 167, 255}
        };
        // Distance along the ski, rise, half width and top colour to next station.
        struct Station { float z, rise, width; Paint paint; };
        const Station profile[] = {
            {-.82f,.042f,.044f,red}, {-.79f,.023f,.061f,red},
            {-.70f,.003f,.066f,white}, {-.67f,0,.066f,graphite},
            {-.60f,0,.065f,red}, {-.55f,0,.064f,graphite},
            {0,0,.053f,graphite}, {.54f,0,.063f,red},
            {.63f,0,.066f,white}, {.67f,0,.067f,graphite},
            {.71f,0,.068f,red}, {.83f,.008f,.070f,red},
            {.92f,.036f,.066f,red}, {.98f,.078f,.050f,red},
            {1.01f,.109f,.024f,red}, {1.015f,.115f,.009f,red}
        };
        const auto& skin = model.skins.front();
        for (size_t j = 0; j < skin.joints.size(); ++j) {
            const auto& name = model.nodes[skin.joints[j]].name;
            if (name != "mixamorig:LeftFoot" && name != "mixamorig:RightFoot") continue;
            const float x = name == "mixamorig:LeftFoot" ? .0753f : -.0753f;
            using V = glm::vec3;
            auto quad = [&](V a, V b, V c, V d, Paint paint) {
                const V n = glm::normalize(glm::cross(b - a, c - a));
                for (V p : {a,b,c,a,c,d})
                    vertices.push_back({p, n, glm::vec2((paint + .5f) / 4.f, .5f), float(j)});
            };
            // Join two cross sections with outward-facing surfaces.
            auto segment = [&](Station a, Station b, float bottom, float top,
                               Paint side, bool start, bool end) {
                V l(x-a.width,top+a.rise,a.z), r(x+a.width,top+a.rise,a.z);
                V L(x-b.width,top+b.rise,b.z), R(x+b.width,top+b.rise,b.z);
                V h(0,top-bottom,0);
                quad(l,L,R,r,a.paint);
                quad(l-h,r-h,R-h,L-h,graphite);
                quad(l,l-h,L-h,L,side);
                quad(r,R,R-h,r-h,side);
                if (start) quad(l,r,r-h,l-h,side);
                if (end) quad(L,L-h,R-h,R,side);
            };
            constexpr size_t stations = sizeof(profile) / sizeof(profile[0]);
            // Sample both bottom edges, including the curved tips and tails.
            for (size_t k = 1; k < stations; ++k) {
                const auto& a = profile[k-1];
                const auto& b = profile[k];
                const int steps = int(std::ceil((b.z - a.z) / .08f));
                for (int n = k == 1 ? 0 : 1; n <= steps; ++n) {
                    const float t = float(n) / steps;
                    for (float side : {-1.f, 1.f}) {
                        contacts.push_back({V(x + side * glm::mix(a.width,b.width,t),
                            glm::mix(a.rise,b.rise,t) - lift, glm::mix(a.z,b.z,t)), j});
                    }
                }
            }
            for (size_t k = 1; k < stations; ++k)
                segment(profile[k-1],profile[k],-lift,-.016f,steel,k==1,k==stations-1);

            auto binding = [&](float back, float front, float width, float height, Paint paint) {
                segment({back,0,width,paint},{front,0,width,paint},-.016f,height,paint,true,true);
            };
            binding(-.12f,.222f,.054f,0,graphite);
            binding(-.126f,-.076f,.049f,.052f,steel);
            binding(-.132f,-.108f,.041f,.062f,red);
            binding(.177f,.226f,.048f,.031f,red);
        }
        count = static_cast<GLsizei>(vertices.size());
        glGenVertexArrays(1,&vao);
        glBindVertexArray(vao);
        glGenBuffers(1,&buffer);
        glBindBuffer(GL_ARRAY_BUFFER,buffer);
        glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),GL_STATIC_DRAW);
        for (GLuint i = 0; i < 4; ++i) glEnableVertexAttribArray(i);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),BUFFER_OFFSET(offsetof(Vertex,position)));
        glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),BUFFER_OFFSET(offsetof(Vertex,normal)));
        glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),BUFFER_OFFSET(offsetof(Vertex,uv)));
        glVertexAttribPointer(3,1,GL_FLOAT,GL_FALSE,sizeof(Vertex),BUFFER_OFFSET(offsetof(Vertex,joint)));
        glBindVertexArray(0);
        glGenTextures(1,&palette);
        glBindTexture(GL_TEXTURE_2D,palette);
        glTexImage2D(GL_TEXTURE_2D,0,GL_SRGB8,4,1,0,GL_RGBA,GL_UNSIGNED_BYTE,colors);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    }

    void draw() const {
        glBindVertexArray(vao);
        glVertexAttrib4f(4,1,0,0,0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D,palette);
        glDrawArrays(GL_TRIANGLES,0,count);
        glBindVertexArray(0);
    }

    void cleanup() {
        glDeleteTextures(1,&palette);
        glDeleteBuffers(1,&buffer);
        glDeleteVertexArrays(1,&vao);
    }
};
