#include "shader.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <regex>
#include <set>
#include <sstream>
#include <vector>

namespace {
namespace fs = std::filesystem;

struct ShaderSource {
    std::ostringstream text;
    std::vector<fs::path> paths;
    std::set<fs::path> active;

    bool expand(const fs::path& filename) {
        const auto path = filename.lexically_normal();
        std::ifstream file(path);
        if (!file) {
            std::cerr << "Cannot open shader " << path << '\n';
            return false;
        }
        if (!active.insert(path).second) {
            std::cerr << "Circular shader include at " << path << '\n';
            return false;
        }

        const size_t id = paths.size();
        paths.push_back(path);
        if (id != 0) text << "#line 1 " << id << '\n';
        static const std::regex include(R"glsl(^\s*#\s*include\s*"([^"]+)"\s*(?://.*)?$)glsl");
        std::string line;
        size_t number = 0;
        while (std::getline(file, line)) {
            ++number;
            std::smatch match;
            if (std::regex_match(line, match, include)) {
                if (!expand(path.parent_path() / match[1].str())) {
                    std::cerr << "Included from " << path << ':' << number << '\n';
                    return false;
                }
                text << "#line " << number + 1 << ' ' << id << '\n';
            } else {
                text << line << '\n';
            }
        }
        active.erase(path);
        return true;
    }

    void printPaths() const {
        for (size_t i = 0; i < paths.size(); ++i)
            std::cerr << "Source " << i << " = " << paths[i] << '\n';
    }
};
}

GLuint LoadShadersFromFile(const char* vertexPath, const char* fragmentPath)
{
    ShaderSource vertex, fragment;
    if (!vertex.expand(vertexPath) || !fragment.expand(fragmentPath)) return 0;
    GLuint program = LoadShadersFromString(vertex.text.str(), fragment.text.str());
    if (!program) {
        vertex.printPaths();
        fragment.printPaths();
    }
    return program;
}

GLuint LoadShadersFromString(std::string VertexShaderCode, std::string FragmentShaderCode)
{
	// Create the shaders
	GLuint VertexShaderID = glCreateShader(GL_VERTEX_SHADER);
	GLuint FragmentShaderID = glCreateShader(GL_FRAGMENT_SHADER);

	GLint Result = GL_FALSE;
	int InfoLogLength;

	// Compile Vertex shader
	printf("Compiling vertex shader\n");
	char const *VertexSourcePointer = VertexShaderCode.c_str();
	glShaderSource(VertexShaderID, 1, &VertexSourcePointer, NULL);
	glCompileShader(VertexShaderID);

	// Check Vertex Shader
	glGetShaderiv(VertexShaderID, GL_COMPILE_STATUS, &Result);
	if (!Result) {
		printf("Error compiling vertex shader\n");
		glGetShaderiv(VertexShaderID, GL_INFO_LOG_LENGTH, &InfoLogLength);
		if (InfoLogLength > 0) {
			std::vector<char> VertexShaderErrorMessage(InfoLogLength + 1);
			glGetShaderInfoLog(VertexShaderID, InfoLogLength, NULL, &VertexShaderErrorMessage[0]);
			printf("%s\n", &VertexShaderErrorMessage[0]);
		}
		glDeleteShader(VertexShaderID);
		glDeleteShader(FragmentShaderID);
		return 0;
	}

	// Compile Fragment Shader
	printf("Compiling fragment shader\n");
	char const *FragmentSourcePointer = FragmentShaderCode.c_str();
	glShaderSource(FragmentShaderID, 1, &FragmentSourcePointer, NULL);
	glCompileShader(FragmentShaderID);

	// Check Fragment Shader
	glGetShaderiv(FragmentShaderID, GL_COMPILE_STATUS, &Result);
	if (!Result) {
		printf("Error compiling fragment shader\n");
		glGetShaderiv(FragmentShaderID, GL_INFO_LOG_LENGTH, &InfoLogLength);
		if (InfoLogLength > 0)
		{
			std::vector<char> FragmentShaderErrorMessage(InfoLogLength + 1);
			glGetShaderInfoLog(FragmentShaderID, InfoLogLength, NULL, &FragmentShaderErrorMessage[0]);
			printf("%s\n", &FragmentShaderErrorMessage[0]);
		}
		glDeleteShader(VertexShaderID);
		glDeleteShader(FragmentShaderID);
		return 0;
	}

	// Link program
	printf("Linking program\n");
	GLuint ProgramID = glCreateProgram();
	glAttachShader(ProgramID, VertexShaderID);
	glAttachShader(ProgramID, FragmentShaderID);
	glLinkProgram(ProgramID);

	// Check programme
	glGetProgramiv(ProgramID, GL_LINK_STATUS, &Result);
	if (!Result) {
		printf("Error linking program\n");
		glGetProgramiv(ProgramID, GL_INFO_LOG_LENGTH, &InfoLogLength);
		if (InfoLogLength > 0)
		{
			std::vector<char> ProgramErrorMessage(InfoLogLength + 1);
			glGetProgramInfoLog(ProgramID, InfoLogLength, NULL, &ProgramErrorMessage[0]);
			printf("%s\n", &ProgramErrorMessage[0]);
		}
		glDeleteProgram(ProgramID);
		glDeleteShader(VertexShaderID);
		glDeleteShader(FragmentShaderID);
		return 0;
	}

	glDetachShader(ProgramID, VertexShaderID);
	glDetachShader(ProgramID, FragmentShaderID);

	glDeleteShader(VertexShaderID);
	glDeleteShader(FragmentShaderID);

	return ProgramID;
}
