#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/string_cast.hpp>

// GLTF model loader
#define TINYGLTF_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define BUFFER_OFFSET(i) ((char *)NULL + (i))

#include <tiny_gltf.h>

#include <render/shader.h>
#include <render/framebuffer.h>
#include <render/skis.h>

#include <algorithm>
#include <vector>
#include <iomanip>
#include <sstream>
#include <iostream>
#define _USE_MATH_DEFINES
#include <math.h>

static GLFWwindow *window;
static void key_callback(GLFWwindow *window, int key, int scancode, int action, int mode);

static const glm::vec3 up(0, 1, 0);

// Direction of sunlight travelling towards the snow.
struct Sunlight {
    static constexpr int resolution = 2048;
    GLuint framebuffer = 0, depthTexture = 0;
    float azimuth = 0.95f;
    glm::vec3 direction;
    glm::mat4 lightSpaceMatrix;

    bool initialize() {
        glGenFramebuffers(1, &framebuffer);
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
        glGenTextures(1, &depthTexture);
        glBindTexture(GL_TEXTURE_2D, depthTexture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, resolution, resolution,
                     0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
        const float border[] = {1, 1, 1, 1};
        glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthTexture, 0);
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);
        bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return complete;
    }

    void beginDepthPass(glm::vec3 focus) {
        direction = glm::normalize(glm::vec3(-cos(azimuth), -1.15f, -sin(azimuth)));
        glm::mat4 lightView = glm::lookAt(focus - direction * 2000.f, focus, up);
        lightSpaceMatrix = glm::ortho(-1500.f, 1500.f, -1500.f, 1500.f, 1.f, 4000.f) * lightView;
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
        glViewport(0, 0, resolution, resolution);
        glClear(GL_DEPTH_BUFFER_BIT);
    }

    void apply(GLuint program) const {
        glUniform3fv(glGetUniformLocation(program, "lightDirection"), 1, &direction[0]);
        glUniformMatrix4fv(glGetUniformLocation(program, "lightSpaceMatrix"), 1,
                           GL_FALSE, &lightSpaceMatrix[0][0]);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, depthTexture);
        glUniform1i(glGetUniformLocation(program, "shadowMap"), 1);
        glActiveTexture(GL_TEXTURE0);
    }

    void cleanup() {
        glDeleteTextures(1, &depthTexture);
        glDeleteFramebuffers(1, &framebuffer);
    }
};

#include <render/terrain.h>
#include <render/snow_tree.h>

static GLuint LoadTextureTileBox(const char *texture_file_path) {
    int w, h, channels;
    uint8_t* img = stbi_load(texture_file_path, &w, &h, &channels, 3);
    GLuint texture;
    glGenTextures(1, &texture);  
    glBindTexture(GL_TEXTURE_2D, texture);  

    // To tile textures on a box, we set wrapping to repeat
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    if (img) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, img);
    } else {
        std::cout << "Failed to load texture " << texture_file_path << std::endl;
    }
    stbi_image_free(img);

    return texture;
}

struct Skier {
    Skis skis;
    GLuint palette = 0;
	GLuint programID = 0, depthProgram = 0;
    glm::mat4 modelMatrix{1.f};

    tinygltf::Model model;

	// Each VAO corresponds to each mesh primitive in the GLTF model
	struct PrimitiveObject {
		GLuint vao;
		GLenum mode, type;
        GLsizei count;
        size_t offset;
	};
	std::vector<PrimitiveObject> primitiveObjects;

	// Skinning 
	struct SkinObject {
		// Transforms the geometry into the space of the respective joint
		std::vector<glm::mat4> inverseBindMatrices;  

		// Transforms the geometry following the movement of the joints
		std::vector<glm::mat4> globalJointTransforms;

		// Combined transforms
		std::vector<glm::mat4> jointMatrices;
	};
	std::vector<SkinObject> skinObjects;

	// Animation 
	struct SamplerObject {
		std::vector<float> input;
		std::vector<glm::vec4> output;
	};
	struct AnimationObject {
		float duration = 0.0f;
		std::vector<SamplerObject> samplers;	// Animation data
	};
	std::vector<AnimationObject> animationObjects;

	struct Pose {
		glm::vec3 translation{0.0f};
		glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
		glm::vec3 scale{1.0f};

		explicit Pose(const tinygltf::Node& node) {
			if (node.translation.size() == 3) translation = glm::make_vec3(node.translation.data());
			if (node.scale.size() == 3) scale = glm::make_vec3(node.scale.data());
			if (node.rotation.size() == 4) {
				const auto& q = node.rotation;
				rotation = glm::quat(q[3], q[0], q[1], q[2]);
			}
		}

		glm::mat4 matrix() const {
			return glm::scale(glm::translate(glm::mat4(1.0f), translation)
				* glm::mat4_cast(rotation), scale);
		}
	};

	glm::mat4 getNodeTransform(const tinygltf::Node& node) {
		if (node.matrix.size() == 16) return glm::mat4(glm::make_mat4(node.matrix.data()));
		return Pose(node).matrix();
	}

	void computeLocalNodeTransform(const tinygltf::Model& model, 
		int nodeIndex, 
		std::vector<glm::mat4> &localTransforms)
	{
		// ---------------------------------------
		// ---------------------------------------
		localTransforms[nodeIndex] = getNodeTransform(model.nodes[nodeIndex]);
		for (const int childIndex : model.nodes[nodeIndex].children) {
			computeLocalNodeTransform(model, childIndex, localTransforms);
			
		}
	}

	void computeGlobalNodeTransform(const tinygltf::Model& model, 
		const std::vector<glm::mat4> &localTransforms,
		int nodeIndex, const glm::mat4& parentTransform, 
		std::vector<glm::mat4> &globalTransforms)
	{
		// ----------------------------------------
		// ----------------------------------------
		globalTransforms[nodeIndex] = parentTransform * localTransforms[nodeIndex];
		for (const int childIndex : model.nodes[nodeIndex].children) {
			computeGlobalNodeTransform(model, localTransforms, childIndex, globalTransforms[nodeIndex], globalTransforms);
		}
	}

	std::vector<SkinObject> prepareSkinning(const tinygltf::Model &model) {
		std::vector<SkinObject> skinObjects;

		// In our Blender exporter, the default number of joints that may influence a vertex is set to 4, just for convenient implementation in shaders.

		for (size_t i = 0; i < model.skins.size(); i++) {
			SkinObject skinObject;

			const tinygltf::Skin &skin = model.skins[i];

			// Read inverseBindMatrices
			const tinygltf::Accessor &accessor = model.accessors[skin.inverseBindMatrices];
			assert(accessor.type == TINYGLTF_TYPE_MAT4);
			const tinygltf::BufferView &bufferView = model.bufferViews[accessor.bufferView];
			const tinygltf::Buffer &buffer = model.buffers[bufferView.buffer];
			const float *ptr = reinterpret_cast<const float *>(
            	buffer.data.data() + accessor.byteOffset + bufferView.byteOffset);
			
			skinObject.inverseBindMatrices.resize(accessor.count);
			for (size_t j = 0; j < accessor.count; j++) {
				float m[16];
				memcpy(m, ptr + j * 16, 16 * sizeof(float));
				skinObject.inverseBindMatrices[j] = glm::make_mat4(m);
			}

			assert(skin.joints.size() == accessor.count);

			skinObject.globalJointTransforms.resize(skin.joints.size());
			skinObject.jointMatrices.resize(skin.joints.size());

			// ----------------------------------------------
			// ----------------------------------------------
			std::vector<glm::mat4> localTransforms;
            localTransforms.reserve(model.nodes.size());
            for (const auto& node : model.nodes) {
                localTransforms.push_back(getNodeTransform(node));
          }

            std::vector<glm::mat4> globalTransforms(model.nodes.size(), glm::mat4(1.0f));
            const int sceneIndex = model.defaultScene >= 0 ? model.defaultScene : 0;
            for (int root : model.scenes[sceneIndex].nodes) {
                computeGlobalNodeTransform(model, localTransforms, root, glm::mat4(1.0f), globalTransforms);
         }
			for (size_t j = 0; j < skin.joints.size(); j++) {
				int nodeIndex = skin.joints[j];
				skinObject.globalJointTransforms[j] = globalTransforms[nodeIndex];
				skinObject.jointMatrices[j] = skinObject.globalJointTransforms[j] * skinObject.inverseBindMatrices[j];
			}



			// ----------------------------------------------

			skinObjects.push_back(skinObject);
		}
		return skinObjects;
	}

	std::vector<AnimationObject> prepareAnimation(const tinygltf::Model &model) 
	{
		std::vector<AnimationObject> animationObjects;
		for (const auto &anim : model.animations) {
			AnimationObject animationObject;
			
			for (const auto &sampler : anim.samplers) {
				SamplerObject samplerObject;

				const tinygltf::Accessor &inputAccessor = model.accessors[sampler.input];
				const tinygltf::BufferView &inputBufferView = model.bufferViews[inputAccessor.bufferView];
				const tinygltf::Buffer &inputBuffer = model.buffers[inputBufferView.buffer];

				assert(inputAccessor.componentType == TINYGLTF_COMPONENT_TYPE_FLOAT);
				assert(inputAccessor.type == TINYGLTF_TYPE_SCALAR);

				// Input (time) values
				samplerObject.input.resize(inputAccessor.count);

				const unsigned char *inputPtr = &inputBuffer.data[inputBufferView.byteOffset + inputAccessor.byteOffset];
				const float *inputBuf = reinterpret_cast<const float*>(inputPtr);

				// Read input (time) values
				int stride = inputAccessor.ByteStride(inputBufferView);
				for (size_t i = 0; i < inputAccessor.count; ++i) {
					samplerObject.input[i] = *reinterpret_cast<const float*>(inputPtr + i * stride);
				}
				
				if (!samplerObject.input.empty()) {
					animationObject.duration = std::max(animationObject.duration, samplerObject.input.back());
				}

				const tinygltf::Accessor &outputAccessor = model.accessors[sampler.output];
				const tinygltf::BufferView &outputBufferView = model.bufferViews[outputAccessor.bufferView];
				const tinygltf::Buffer &outputBuffer = model.buffers[outputBufferView.buffer];

				assert(outputAccessor.componentType == TINYGLTF_COMPONENT_TYPE_FLOAT);

				const unsigned char *outputPtr = &outputBuffer.data[outputBufferView.byteOffset + outputAccessor.byteOffset];
				const float *outputBuf = reinterpret_cast<const float*>(outputPtr);

				int outputStride = outputAccessor.ByteStride(outputBufferView);
				
				// Output values
				samplerObject.output.resize(outputAccessor.count, glm::vec4(0.0f));
				
				for (size_t i = 0; i < outputAccessor.count; ++i) {

					if (outputAccessor.type == TINYGLTF_TYPE_VEC3) {
						memcpy(&samplerObject.output[i], outputPtr + i * outputStride, 3 * sizeof(float));
					} else if (outputAccessor.type == TINYGLTF_TYPE_VEC4) {
						memcpy(&samplerObject.output[i], outputPtr + i * outputStride, 4 * sizeof(float));
					} else {
						std::cout << "Unsupport accessor type ..." << std::endl;
					}

				}

				animationObject.samplers.push_back(samplerObject);			
			}

			animationObjects.push_back(animationObject);
		}
		return animationObjects;
	}

    enum class Animation { Idle, Stop, TurnLeft, TurnRight, Accelerate };
    Animation action = Animation::Idle;
    float turn = 0.f, brake = 0.f, tuck = 0.f;
    float heading = 0.f, cameraHeading = 0.f;
    static constexpr float cruiseSpeed = 440.f;
    float speed = cruiseSpeed;

    void advance(Animation next, float dt) {
        action = next;
        const float steer = action == Animation::TurnLeft ? 1.f :
                            action == Animation::TurnRight ? -1.f : 0.f;
        const bool stopping = action == Animation::Stop;
        // Blend from the current pose, including when a turn is interrupted.
        const float blend = 1.f - std::exp(-8.f * dt);
        turn += (steer - turn) * blend;
        brake += (float(stopping) - brake) * (1.f - std::exp(-6.f * dt));
        tuck += (float(action == Animation::Accelerate) - tuck) * blend;

        // Only braking affects speed. Clamp to zero so S never reverses travel.
        speed = glm::clamp(speed + (stopping ? -100.f : 125.f) * dt, 0.f, cruiseSpeed);
        if (!stopping) heading += glm::radians(100.f) * turn * dt;
        // Follow the travel heading with a short lag, independent of the skid.
        cameraHeading += (heading - cameraHeading) * (1.f - std::exp(-5.f * dt));
    }

    void resetMotion() {
        action = Animation::Idle;
        turn = brake = tuck = heading = cameraHeading = 0.f;
        speed = cruiseSpeed;
    }

    void applySkiingPose(std::vector<Pose>& poses) {
        auto rx = [](float d) { return glm::angleAxis(glm::radians(d), glm::vec3(1,0,0)); };
        auto ry = [](float d) { return glm::angleAxis(glm::radians(d), glm::vec3(0,1,0)); };
        auto rz = [](float d) { return glm::angleAxis(glm::radians(d), glm::vec3(0,0,1)); };

        // Local +X is the skier's left. During a sideways stop it points uphill.
        const float bank = -21.f * turn - 24.f * brake;
        glm::quat spinePitch = rx(0);
        Pose *neck = nullptr, *head = nullptr;
        for (size_t i = 0; i < model.nodes.size(); ++i) {
            const auto& name = model.nodes[i].name;
            Pose& pose = poses[i];
            if (name == "mixamorig:Hips") {
                pose.translation = glm::vec3(0, .83f, -.06f);
                pose.rotation = rx(0);
            } else if (name == "mixamorig:Spine" || name == "mixamorig:Spine1" ||
                       name == "mixamorig:Spine2" || name == "mixamorig:Neck" ||
                       name == "mixamorig:Head") {
                const auto q = pose.rotation;
                pose.rotation = glm::normalize(glm::quat(q.w, q.x, 0.f, 0.f));
                if (name == "mixamorig:Neck") neck = &pose;
                else if (name == "mixamorig:Head") head = &pose;
                else {
                    spinePitch = spinePitch * pose.rotation;
                    if (name == "mixamorig:Spine")
                        pose.rotation = rz(bank) * rx(17.f * tuck) * pose.rotation;
                }
            }

            const float side = name.find("Left") != std::string::npos ? 1.f : -1.f;
            const float outside = std::max(0.f, -turn * side);
            // Straighten the outside thigh slightly and flex the shin to keep
            // the same ankle height. Cancel both rotations at the ski.
            const float thigh = -40.f + 6.f * outside;
            const float shin = glm::degrees(std::acos(std::cos(glm::radians(20.f)) +
                (.270f / .346f) * (std::cos(glm::radians(-40.f)) - std::cos(glm::radians(thigh)))));
            if (name == "mixamorig:LeftUpLeg" || name == "mixamorig:RightUpLeg")
                pose.rotation = rx(thigh);
            else if (name == "mixamorig:LeftLeg" || name == "mixamorig:RightLeg")
                pose.rotation = rx(shin - thigh);
            else if (name == "mixamorig:LeftFoot" || name == "mixamorig:RightFoot")
                pose.rotation = rx(-shin);
            else if (name == "mixamorig:LeftToeBase" || name == "mixamorig:RightToeBase")
                pose.rotation = rx(0);

            // Sweep both arms back, then fold the forearms towards the lower back.
            if (name == "mixamorig:LeftShoulder" || name == "mixamorig:RightShoulder")
                pose.rotation = glm::slerp(pose.rotation, rx(0), tuck);
            else if (name == "mixamorig:LeftArm" || name == "mixamorig:RightArm")
                pose.rotation = glm::slerp(pose.rotation, rx(-63.f) * ry(80.f * side), tuck);
            else if (name == "mixamorig:LeftForeArm" || name == "mixamorig:RightForeArm")
                pose.rotation = glm::slerp(pose.rotation, ry(97.f * side), tuck);
            else if (name == "mixamorig:LeftHand" || name == "mixamorig:RightHand")
                pose.rotation = glm::slerp(pose.rotation, rx(0), tuck);
        }

        // Split the counter-turn across neck and head in travel space. Applying
        // yaw directly in the tilted neck frame would point the face uphill.
        if (neck && head) {
            const auto body = ry(90.f * brake) * rz(bank) * rx(17.f * tuck) * spinePitch;
            const auto neckPitch = spinePitch * neck->rotation;
            const auto neckTarget = ry(45.f * brake) * rz(-21.f * turn) * rx(8.5f * tuck) * neckPitch;
            const auto gaze = rz(-21.f * turn) * neckPitch * head->rotation;
            neck->rotation = glm::inverse(body) * neckTarget;
            head->rotation = glm::inverse(neckTarget) * gaze;
        }
    }

	void updateAnimation(
		const tinygltf::Model &model, 
		const tinygltf::Animation &anim, 
		const AnimationObject &animationObject, 
		float time,
		std::vector<glm::mat4> &nodeTransforms) 
	{
		// Channels replace individual components of the original local pose.
		std::vector<Pose> poses;
		poses.reserve(model.nodes.size());
		for (const auto& node : model.nodes) poses.emplace_back(node);

		// Loop the whole clip together. Shorter tracks hold their last key.
		float t = animationObject.duration > 0 ? std::fmod(time, animationObject.duration) : 0;
		if (t < 0) t += animationObject.duration;
		for (const auto& channel : anim.channels) {
			const auto& track = animationObject.samplers[channel.sampler];
			const auto& times = track.input;
			if (times.empty()) continue;

			const auto upper = std::upper_bound(times.begin(), times.end(), t);
			const size_t a = upper == times.begin() ? 0 : (upper - times.begin()) - 1;
			const size_t b = upper == times.end() ? a : upper - times.begin();
			float alpha = 0.0f;
			if (a != b && anim.samplers[channel.sampler].interpolation != "STEP")
				alpha = (t - times[a]) / (times[b] - times[a]);

			auto& pose = poses[channel.target_node];
			const auto& x = track.output[a];
			const auto& y = track.output[b];
			if (channel.target_path == "rotation") {
				// glTF stores xyzw, GLM's quaternion constructor takes wxyz.
				glm::quat q0(x.w, x.x, x.y, x.z), q1(y.w, y.x, y.y, y.z);
				pose.rotation = glm::normalize(glm::slerp(q0, q1, alpha));
			} else if (channel.target_path == "translation") {
				pose.translation = glm::mix(glm::vec3(x), glm::vec3(y), alpha);
			} else if (channel.target_path == "scale") {
				pose.scale = glm::mix(glm::vec3(x), glm::vec3(y), alpha);
			}
		}

		if (anim.name == "crouch") {
            applySkiingPose(poses);
      }
		for (size_t i = 0; i < poses.size(); ++i) {
			const auto& node = model.nodes[i];
			nodeTransforms[i] = node.matrix.empty() ? poses[i].matrix() : getNodeTransform(node);
		}
	}

	void updateSkinning(const std::vector<glm::mat4> &nodeTransforms) {

		// -------------------------------------------------

		// -------------------------------------------------
		for (size_t i = 0; i < model.skins.size(); i++) {
			const tinygltf::Skin &skin = model.skins[i];
			SkinObject& skinObject = skinObjects[i];

			std::vector<glm::mat4> globalTransforms(model.nodes.size(), glm::mat4(1.0f));
			const int sceneIndex = model.defaultScene >= 0 ? model.defaultScene : 0;
            for (int root : model.scenes[sceneIndex].nodes) {
                computeGlobalNodeTransform(model, nodeTransforms, root, glm::mat4(1.0f), globalTransforms);
}
			for (size_t j = 0; j < skin.joints.size(); j++) {
				int nodeIndex = skin.joints[j];
				skinObjects[i].globalJointTransforms[j] = globalTransforms[nodeIndex];
				skinObjects[i].jointMatrices[j] = skinObjects[i].globalJointTransforms[j] * skinObjects[i].inverseBindMatrices[j];
			}
		}
	}

	void update(float time) {

		// -------------------------------------------------
		if (model.animations.empty()) return;
		const tinygltf::Animation &animation = model.animations[16];
		const AnimationObject &animationObject = animationObjects[16];

		std::vector<glm::mat4> nodeTransforms(model.nodes.size(), glm::mat4(1.0f));
		updateAnimation(model, animation, animationObject, time, nodeTransforms);
		updateSkinning(nodeTransforms);

	}

	bool loadModel(tinygltf::Model &model, const char *filename) {
		tinygltf::TinyGLTF loader;
		std::string err;
		std::string warn;

        bool res = loader.LoadBinaryFromFile(&model, &err, &warn, filename);		
		if (!warn.empty()) {
			std::cout << "WARN: " << warn << std::endl;
		}

		if (!err.empty()) {
			std::cout << "ERR: " << err << std::endl;
		}

		if (!res)
			std::cout << "Failed to load glTF: " << filename << std::endl;
		else
			std::cout << "Loaded glTF: " << filename << std::endl;

		return res;
	}

	bool initialize() {
		if (!loadModel(model, "../lab2/skier_n8syvt.glb")) {
            return false;
        }

        // All skier meshes share one glTF base-colour palette.
        if (model.materials.empty()) return false;
        const int index = model.materials.front().pbrMetallicRoughness.baseColorTexture.index;
        if (index < 0 || size_t(index) >= model.textures.size()) return false;
        const int source = model.textures[index].source;
        if (source < 0 || size_t(source) >= model.images.size()) return false;
        const auto& image = model.images[source];
        if (image.image.empty() || image.bits != 8 ||
            (image.component != 3 && image.component != 4)) return false;

        glGenTextures(1, &palette);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, palette);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        // Decode sRGB before the fragment shader applies lighting.
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8, image.width, image.height, 0,
                     image.component == 4 ? GL_RGBA : GL_RGB, GL_UNSIGNED_BYTE, image.image.data());
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

		// Prepare buffers for rendering
		uploadBuffers();
        primitiveObjects = bindModel(model);

		// Prepare joint matrices
		skinObjects = prepareSkinning(model);
        if (skinObjects.empty()) return false;
        skis.initialize(model);

		// Prepare animation data 
		animationObjects = prepareAnimation(model);

		// Create and compile our GLSL program from the shaders
		programID = LoadShadersFromFile("../lab2/skier.vert","../lab2/skier.frag");
		// Both passes use identical vertex skinning.
        depthProgram = LoadShadersFromFile("../lab2/skier.vert", "../lab2/depth.frag");
        return programID && depthProgram && !skinObjects.empty() &&
               !skinObjects[0].jointMatrices.empty() && skinObjects[0].jointMatrices.size() <= 50;
    }

    

		std::map<int, GLuint> vbos;

    void uploadBuffers() {
        for (size_t i = 0; i < model.bufferViews.size(); ++i) {
            const auto& view = model.bufferViews[i];
            if (!view.target) continue;
            const auto& data = model.buffers[view.buffer].data;
            glGenBuffers(1, &vbos[i]);
            glBindBuffer(GL_ARRAY_BUFFER, vbos[i]);
            glBufferData(GL_ARRAY_BUFFER, view.byteLength, data.data() + view.byteOffset, GL_STATIC_DRAW);
        }
    }

    void bindMesh(std::vector<PrimitiveObject> &primitiveObjects,
                  tinygltf::Model &model, tinygltf::Mesh &mesh) {
        // Each mesh can contain several primitives (or parts), each we need to 
		// bind to an OpenGL vertex array object
		for (size_t i = 0; i < mesh.primitives.size(); ++i) {

			tinygltf::Primitive primitive = mesh.primitives[i];
			tinygltf::Accessor indexAccessor = model.accessors[primitive.indices];

			GLuint vao;
			glGenVertexArrays(1, &vao);
			glBindVertexArray(vao);

			for (auto &attrib : primitive.attributes) {
				tinygltf::Accessor accessor = model.accessors[attrib.second];
				int byteStride =
					accessor.ByteStride(model.bufferViews[accessor.bufferView]);
				glBindBuffer(GL_ARRAY_BUFFER, vbos[accessor.bufferView]);

				int size = 1;
				if (accessor.type != TINYGLTF_TYPE_SCALAR) {
					size = accessor.type;
				}

				int vaa = -1;
				if (attrib.first.compare("POSITION") == 0) vaa = 0;
				if (attrib.first.compare("NORMAL") == 0) vaa = 1;
				if (attrib.first.compare("TEXCOORD_0") == 0) vaa = 2;
				if (attrib.first.compare("JOINTS_0") == 0) vaa = 3;
				if (attrib.first.compare("WEIGHTS_0") == 0) vaa = 4;
				if (vaa > -1) {
					glEnableVertexAttribArray(vaa);
					glVertexAttribPointer(vaa, size, accessor.componentType,
										accessor.normalized ? GL_TRUE : GL_FALSE,
										byteStride, BUFFER_OFFSET(accessor.byteOffset));
				} else {
					std::cout << "vaa missing: " << attrib.first << std::endl;
				}
			}

			// Record VAO for later use
			PrimitiveObject primitiveObject;
			primitiveObject.vao = vao;
			glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, vbos.at(indexAccessor.bufferView));
            primitiveObject.mode = primitive.mode;
            primitiveObject.count = indexAccessor.count;
            primitiveObject.type = indexAccessor.componentType;
            primitiveObject.offset = indexAccessor.byteOffset;
			primitiveObjects.push_back(primitiveObject);

			glBindVertexArray(0);
		}
	}

	void bindModelNodes(std::vector<PrimitiveObject> &primitiveObjects, 
						tinygltf::Model &model,
						tinygltf::Node &node) {
		// Bind buffers for the current mesh at the node
		if ((node.mesh >= 0) && (node.mesh < model.meshes.size())) {
			bindMesh(primitiveObjects, model, model.meshes[node.mesh]);
		}

		// Recursive into children nodes
		for (size_t i = 0; i < node.children.size(); i++) {
			assert((node.children[i] >= 0) && (node.children[i] < model.nodes.size()));
			bindModelNodes(primitiveObjects, model, model.nodes[node.children[i]]);
		}
	}

	std::vector<PrimitiveObject> bindModel(tinygltf::Model &model) {
		std::vector<PrimitiveObject> primitiveObjects;

		const tinygltf::Scene &scene = model.scenes[model.defaultScene];
		for (size_t i = 0; i < scene.nodes.size(); ++i) {
			assert((scene.nodes[i] >= 0) && (scene.nodes[i] < model.nodes.size()));
			bindModelNodes(primitiveObjects, model, model.nodes[scene.nodes[i]]);
		}

		return primitiveObjects;
	}

    void placeOnTerrain(glm::vec3 position) {
        // Rotate the skid about the slope normal, independently of travel.
        const auto frame = terrainFrame(position, heading);
        const auto body = glm::rotate(frame, glm::radians(90.f) * brake, up);
        modelMatrix = glm::scale(body, glm::vec3(65.f));
        modelMatrix = glm::translate(modelMatrix, up * Skis::lift);

        // A tangent plane can cut through a concave hill. Lift the rigid pair
        // just enough for the highest contact, including the outside ski in turns.
        float clearance = 0.f;
        const auto& joints = skinObjects[0].jointMatrices;
        for (const auto& contact : skis.contacts) {
            const auto p = modelMatrix * (joints[contact.joint] * glm::vec4(contact.point, 1));
            clearance = std::max(clearance, getTerrainHeight(p.x, p.z) - p.y);
        }
        modelMatrix[3].y += clearance + .05f; // small margin for triangle interpolation
    }

	void draw(GLuint program, const glm::mat4& vp, const Sunlight* sun) {
        glUseProgram(program);
        if (sun) {
            sun->apply(program);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, palette);
            glUniform1i(glGetUniformLocation(program, "textureSampler"), 0);
            glUniform1i(glGetUniformLocation(program, "useTexture"), GL_TRUE);
        }
        glUniformMatrix4fv(glGetUniformLocation(program, "VP"), 1, GL_FALSE, &vp[0][0]);
        glUniformMatrix4fv(glGetUniformLocation(program, "model"), 1, GL_FALSE, &modelMatrix[0][0]);
        const auto& joints = skinObjects[0].jointMatrices;
        glUniformMatrix4fv(glGetUniformLocation(program, "jointMatrices[0]"),
                           joints.size(), GL_FALSE, &joints[0][0][0]);

        // bindModel already collected the primitives in scene traversal order.
        for (const auto& primitive : primitiveObjects) {
            glBindVertexArray(primitive.vao);
            glDrawElements(primitive.mode, primitive.count, primitive.type, BUFFER_OFFSET(primitive.offset));
        }
        skis.draw();
    }

    void cleanup() {
        skis.cleanup();
        glDeleteTextures(1, &palette);
        for (const auto& primitive : primitiveObjects)
            glDeleteVertexArrays(1, &primitive.vao);
        for (const auto& buffer : vbos)
            glDeleteBuffers(1, &buffer.second);
        glDeleteProgram(depthProgram);
        glDeleteProgram(programID);
    }
};

struct Skybox {
	glm::vec3 scale;		// Size of the box in each axis

GLfloat vertex_buffer_data[72] = {
    // Front face
		-1.0f, -1.0f, 1.0f, 
		1.0f, -1.0f, 1.0f, 
		1.0f, 1.0f, 1.0f, 
		-1.0f, 1.0f, 1.0f, 
		
		// Back face 
		1.0f, -1.0f, -1.0f, 
		-1.0f, -1.0f, -1.0f, 
		-1.0f, 1.0f, -1.0f, 
		1.0f, 1.0f, -1.0f,
		
		// Left face
		-1.0f, -1.0f, -1.0f, 
		-1.0f, -1.0f, 1.0f, 
		-1.0f, 1.0f, 1.0f, 
		-1.0f, 1.0f, -1.0f, 

		// Right face 
		1.0f, -1.0f, 1.0f, 
		1.0f, -1.0f, -1.0f, 
		1.0f, 1.0f, -1.0f, 
		1.0f, 1.0f, 1.0f,

		// Top face
		-1.0f, 1.0f, 1.0f, 
		1.0f, 1.0f, 1.0f, 
		1.0f, 1.0f, -1.0f, 
		-1.0f, 1.0f, -1.0f, 

		// Bottom face
		-1.0f, -1.0f, -1.0f, 
		1.0f, -1.0f, -1.0f, 
		1.0f, -1.0f, 1.0f, 
		-1.0f, -1.0f, 1.0f, 
    };

	GLuint index_buffer_data[36] = {		// 12 triangle faces of a box
		0, 2, 1, 	
		0, 3, 2, 
		
		4, 6, 5, 
		4, 7, 6, 

		8, 10, 9, 
		8, 11, 10, 

		12, 14, 13, 
		12, 15, 14, 

		16, 18, 17, 
		16, 19, 18, 

		20, 22, 21, 
		20, 23, 22, 
	};


	GLfloat uv_buffer_data[48]{
		// Right (neg X)
        0.5f, 2.0f/3.0f,
        0.75f, 2.0f/3.0f,
        0.75f, 1.0f/3.0f,
        0.5f, 1.0f/3.0f,

		// Left (pos X)
        0.0f, 2.0f/3.0f,
        0.25f, 2.0f/3.0f,
        0.25f, 1.0f/3.0f,
        0.0f, 1.0f/3.0f,

		// In front (pos Z)
		0.25f, 2.0f/3.0f,
        0.5f, 2.0f/3.0f,
        0.5f, 1.0f/3.0f,
        0.25f, 1.0f/3.0f,

		// Behind (neg Z)
		0.75f, 2.0f/3.0f,
		1.0f, 2.0f/3.0f,
		1.0f, 1.0f/3.0f,
		0.75f, 1.0f/3.0f,

		// Bottom (neg Y) 
		0.25f, 1.0f/3.0f,
		0.5f, 1.0f/3.0f,
		0.5f, 0.0f,
		0.25f, 0.0f,

		// Top (pos Y)
		0.25f, 1.0f,
		0.5f, 1.0f,
		0.5f, 2.0f/3.0f,
		0.25f, 2.0f/3.0f
	};

	GLuint vertexArrayID; 
	GLuint vertexBufferID;
	GLuint uvBufferID;
	GLuint indexBufferID;
	GLuint programID;
	GLuint textureID;
	GLuint mvpMatrixID;
	GLuint textureSamplerID;
    GLint useTextureID;

void initialize(glm::vec3 scale, GLuint shader, GLuint texture) {
		this->scale = scale;

		programID = shader;
		textureID = texture;

		// Create a vertex array object
		glGenVertexArrays(1, &vertexArrayID);
		glBindVertexArray(vertexArrayID);

		// Create a vertex buffer object to store the vertex data		
		glGenBuffers(1, &vertexBufferID);
		glBindBuffer(GL_ARRAY_BUFFER, vertexBufferID);
		glBufferData(GL_ARRAY_BUFFER, sizeof(vertex_buffer_data), vertex_buffer_data, GL_STATIC_DRAW);

		glGenBuffers(1, &uvBufferID);
        glBindBuffer(GL_ARRAY_BUFFER, uvBufferID);
        glBufferData(GL_ARRAY_BUFFER, sizeof(uv_buffer_data), uv_buffer_data,
        GL_STATIC_DRAW);

		// Create an index buffer object to store the index data that defines triangle faces
		glGenBuffers(1, &indexBufferID);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBufferID);
		glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(index_buffer_data), index_buffer_data, GL_STATIC_DRAW);

		mvpMatrixID = glGetUniformLocation(programID, "MVP");
        useTextureID = glGetUniformLocation(programID, "useTexture");
		textureSamplerID = glGetUniformLocation(programID,"textureSampler");
	}

	void render(glm::mat4 cameraMatrix) {
		glUseProgram(programID);
        glUniform1i(useTextureID, GL_TRUE);

		glBindVertexArray(vertexArrayID);

		glEnableVertexAttribArray(0);
		glBindBuffer(GL_ARRAY_BUFFER, vertexBufferID);
		glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, 0);

		glDisableVertexAttribArray(1);
		glVertexAttrib3f(1, 1.0f, 1.0f, 1.0f);

		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBufferID);

        glm::mat4 modelMatrix = glm::mat4(1.0f);    
        modelMatrix = glm::scale(modelMatrix, scale);

		// Set model-view-projection matrix
		glm::mat4 mvp = cameraMatrix * modelMatrix;
		glUniformMatrix4fv(mvpMatrixID, 1, GL_FALSE, &mvp[0][0]);

		glEnableVertexAttribArray(2);
        glBindBuffer(GL_ARRAY_BUFFER, uvBufferID);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 0, 0);
        // Set textureSampler to use texture unit 0
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, textureID);
		glUniform1i(textureSamplerID, 0);
		
		// Draw the box
		glDrawElements(
			GL_TRIANGLES,      // mode
			36,    			   // number of indices
			GL_UNSIGNED_INT,   // type
			(void*)0           // element array buffer offset
		);

		glDisableVertexAttribArray(0);
        glDisableVertexAttribArray(2);
	}

    void cleanup() {
        glDeleteBuffers(1, &vertexBufferID);
        glDeleteBuffers(1, &uvBufferID);
        glDeleteBuffers(1, &indexBufferID);
        glDeleteVertexArrays(1, &vertexArrayID);
    }
};

int main(void)
{
	// Initialise GLFW
	if (!glfwInit())
	{
		std::cerr << "Failed to initialize GLFW." << std::endl;
		return -1;
	}

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE); // For MacOS
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

	// Open a window and create its OpenGL context
	window = glfwCreateWindow(1024, 768, "Lab 2", NULL, NULL);
	if (window == NULL)
	{
		std::cerr << "Failed to open a GLFW window." << std::endl;
		glfwTerminate();
		return -1;
	}
	glfwMakeContextCurrent(window);

	// Ensure we can capture the escape key being pressed below
	glfwSetInputMode(window, GLFW_STICKY_KEYS, GL_TRUE);
	glfwSetKeyCallback(window, key_callback);

	// Load OpenGL functions, gladLoadGL returns the loaded version, 0 on error.
	int version = gladLoadGL(glfwGetProcAddress);
	if (version == 0)
	{
		std::cerr << "Failed to initialize OpenGL context." << std::endl;
		return -1;
	}

    std::cout << "GPU vendor: " << glGetString(GL_VENDOR)
              << "\nGPU renderer: " << glGetString(GL_RENDERER)
              << "\nOpenGL version: " << glGetString(GL_VERSION) << std::endl;

	// Background
	glClearColor(0.2f, 0.2f, 0.25f, 0.0f);

	glEnable(GL_DEPTH_TEST);
	glEnable(GL_CULL_FACE);

    GLuint sceneShader = LoadShadersFromFile("../lab2/box.vert", "../lab2/box.frag");
    GLuint skyboxTexture = LoadTextureTileBox("../lab2/alpine.png");

    Skybox skybox;
    skybox.initialize(glm::vec3(450.0f), sceneShader, skyboxTexture);

    Sunlight sun;
    GLuint floorShader = LoadShadersFromFile("../lab2/floor.vert", "../lab2/terrain.frag");
    if (!floorShader || !sun.initialize()) {
        std::cerr << "Could not initialize floor lighting or shadow map." << std::endl;
        glfwTerminate();
        return -1;
    }
    Terrain terrain;
    terrain.initialize(floorShader, "../lab2/snow_texture.png");

	Skier skier;
    if (!skier.initialize()) {
        std::cerr << "Could not initialize skier." << std::endl;
        glfwTerminate();
        return -1;
    }

    Scenery scenery;
    if (!scenery.initialize()) {
        std::cerr << "Could not initialize trees and rocks." << std::endl;
        glfwTerminate();
        return -1;
    }

    const glm::vec3 start(0.f, getTerrainHeight(0, 0), 0.f);
    glm::vec3 position = start;
    const float followDistance = 260.0f;
    const float cameraHeight = 135.0f;

	glm::mat4 viewMatrix, projectionMatrix;
    glm::float32 FoV = 45;
	glm::float32 zNear = 1.0f;
	glm::float32 zFar = 3750.0f;
    Framebuffer scene;
    GLuint tonemap = LoadShadersFromFile("../lab2/shaders/postprocessing/fullscreen.vert",
                                         "../lab2/shaders/postprocessing/tonemap.frag");
    if (!tonemap || !scene.initialize({GL_RGBA16F}, true)) {
        std::cerr << "Could not initialize HDR rendering." << std::endl;
        glfwTerminate();
        return -1;
    }
    GLuint fullscreenVAO = 0;
    glGenVertexArrays(1, &fullscreenVAO);
    glUseProgram(tonemap);
    glUniform1i(glGetUniformLocation(tonemap, "hdrScene"), 0);
    glUniform1i(glGetUniformLocation(tonemap, "sceneDepth"), 1);
    int result = 0;

    double previous = glfwGetTime();
    double sampleStart = previous;
    unsigned frames = 0;
    do
    {
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        if (width <= 0 || height <= 0) {
            glfwWaitEvents();
            sampleStart = previous = glfwGetTime();
            frames = 0;
            continue;
        }
        if (!scene.resize(width, height)) {
            result = -1;
            break;
        }
        projectionMatrix = glm::perspective(glm::radians(FoV), float(width) / height, zNear, zFar);

        double now = glfwGetTime();
        const float dt = std::min(float(now - previous), 0.1f);
        previous = now;
        using Action = Skier::Animation;
        const int steer = glfwGetKey(window, GLFW_KEY_A) - glfwGetKey(window, GLFW_KEY_D);
        Action next = Action::Idle;
        if (glfwGetKey(window, GLFW_KEY_S)) next = Action::Stop;
        else if (steer > 0) next = Action::TurnLeft;
        else if (steer < 0) next = Action::TurnRight;
        else if (glfwGetKey(window, GLFW_KEY_W)) next = Action::Accelerate;
        sun.azimuth += dt * (glfwGetKey(window, GLFW_KEY_RIGHT) - glfwGetKey(window, GLFW_KEY_LEFT));

        if (glfwGetKey(window, GLFW_KEY_R)) {
            position = start;
            skier.resetMotion();
        } else {
            skier.advance(next, dt);
            const glm::vec3 forward(std::sin(skier.heading), 0, std::cos(skier.heading));
            position += forward * (skier.speed * dt);
        }

        position.y = getTerrainHeight(position.x, position.z);
        terrain.update(position);
        scenery.update(terrain);
        skier.update(static_cast<float>(now));
        skier.placeOnTerrain(position);

        // First pass: render the skier from the sun.
        sun.beginDepthPass(glm::vec3(skier.modelMatrix * glm::vec4(0, 0.9f, 0, 1)));
        scenery.draw(sun.lightSpaceMatrix, nullptr);
        skier.draw(skier.depthProgram, sun.lightSpaceMatrix, nullptr);

        // Second pass: render linear lighting into the HDR scene.
        scene.bind();
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        const glm::vec3 cameraForward(std::sin(skier.cameraHeading), 0, std::cos(skier.cameraHeading));
        glm::vec3 eye = position - cameraForward * followDistance;
        eye.y = getTerrainHeight(eye.x, eye.z) + cameraHeight;
        viewMatrix = glm::lookAt(eye, position + up * 60.0f, up);
        glm::mat4 vp = projectionMatrix * viewMatrix;

        // The distant sky follows camera rotation only and never occludes the snow.
        glDepthMask(GL_FALSE);
        skybox.render(projectionMatrix * glm::mat4(glm::mat3(viewMatrix)));
        glDepthMask(GL_TRUE);
		terrain.render(vp, sun, eye);
        scenery.draw(vp, &sun);
        skier.draw(skier.programID, vp, &sun);

        // Present only after unbinding the framebuffer whose textures we sample.
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, width, height);
        glDisable(GL_DEPTH_TEST);
        glUseProgram(tonemap);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, scene.depthTexture());
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, scene.colorTexture());
        glBindVertexArray(fullscreenVAO);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glBindVertexArray(0);
        glEnable(GL_DEPTH_TEST);

		// Swap buffers
		glfwSwapBuffers(window);
		glfwPollEvents();

        // Measure wall time including buffer swaps, independently of capped physics dt.
        ++frames;
        const double sampleEnd = glfwGetTime();
        const double elapsed = sampleEnd - sampleStart;
        if (elapsed >= 1.0) {
            std::ostringstream title;
            title << "Lab 2 | " << std::fixed << std::setprecision(1)
                  << frames / elapsed << " FPS | " << std::setprecision(2)
                  << 1000.0 * elapsed / frames << " ms/frame";
            glfwSetWindowTitle(window, title.str().c_str());
            frames = 0;
            sampleStart = sampleEnd;
        }

	} // Check if the ESC key was pressed or the window was closed
	while (!glfwWindowShouldClose(window));

	// Clean up
    scene.cleanup();
    glDeleteVertexArrays(1, &fullscreenVAO);
    glDeleteProgram(tonemap);
    skier.cleanup();
    scenery.cleanup();
    terrain.cleanup();
    sun.cleanup();
    glDeleteProgram(floorShader);
    skybox.cleanup();
    glDeleteTextures(1, &skyboxTexture);
    glDeleteProgram(sceneShader);

	// Close OpenGL window and terminate GLFW
	glfwTerminate();

    return result;
}

// Is called whenever a key is pressed/released via GLFW
void key_callback(GLFWwindow *window, int key, int scancode, int action, int mode)
{
	if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
		glfwSetWindowShouldClose(window, GL_TRUE);
}
