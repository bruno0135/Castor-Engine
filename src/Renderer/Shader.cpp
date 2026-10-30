#include "Shader.h"
#include <glm/gtc/type_ptr.hpp>

Shader::Shader() = default;

Shader::~Shader() {
    if (programID != 0) {
        glDeleteProgram(programID);
        programID = 0;
    }
}

bool Shader::LoadFromSource(const char* vertexSource, const char* fragmentSource) {
    if (programID != 0) {
        glDeleteProgram(programID);
        programID = 0;
        uniformLocations.clear();
    }

    GLint success;
    char infoLog[1024];

    // Compile Vertex Shader
    GLuint vertexShader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertexShader, 1, &vertexSource, nullptr);
    glCompileShader(vertexShader);
    glGetShaderiv(vertexShader, GL_COMPILE_STATUS, &success);
    if (!success) {
        glGetShaderInfoLog(vertexShader, sizeof(infoLog), nullptr, infoLog);
        LOG("[Shader Error] Vertex compilation failed:\n{}", infoLog);
        glDeleteShader(vertexShader);
        return false;
    }

    // Compile Fragment Shader
    GLuint fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragmentShader, 1, &fragmentSource, nullptr);
    glCompileShader(fragmentShader);
    glGetShaderiv(fragmentShader, GL_COMPILE_STATUS, &success);
    if (!success) {
        glGetShaderInfoLog(fragmentShader, sizeof(infoLog), nullptr, infoLog);
        LOG("[Shader Error] Fragment compilation failed:\n{}", infoLog);
        glDeleteShader(vertexShader);
        glDeleteShader(fragmentShader);
        return false;
    }

    // Link Program
    programID = glCreateProgram();
    glAttachShader(programID, vertexShader);
    glAttachShader(programID, fragmentShader);
    glLinkProgram(programID);
    glGetProgramiv(programID, GL_LINK_STATUS, &success);
    if (!success) {
        glGetProgramInfoLog(programID, sizeof(infoLog), nullptr, infoLog);
        LOG("[Shader Error] Program linking failed:\n{}", infoLog);
        glDeleteShader(vertexShader);
        glDeleteShader(fragmentShader);
        glDeleteProgram(programID);
        programID = 0;
        return false;
    }

    // Delete shaders as they are linked into our program and no longer necessary
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    LOG("Shader program compiled and linked successfully (ID: {})", programID);
    return true;
}

void Shader::Use() const {
    if (programID != 0) {
        glUseProgram(programID);
    }
}

void Shader::Unuse() const {
    glUseProgram(0);
}

GLint Shader::GetUniformLocation(const std::string& name) const {
    auto it = uniformLocations.find(name);
    if (it != uniformLocations.end()) {
        return it->second;
    }

    GLint location = glGetUniformLocation(programID, name.c_str());
    uniformLocations[name] = location;
    return location;
}

void Shader::SetBool(const std::string& name, bool value) const {
    glUniform1i(GetUniformLocation(name), (int)value);
}

void Shader::SetInt(const std::string& name, int value) const {
    glUniform1i(GetUniformLocation(name), value);
}

void Shader::SetFloat(const std::string& name, float value) const {
    glUniform1f(GetUniformLocation(name), value);
}

void Shader::SetVec3(const std::string& name, const glm::vec3& value) const {
    glUniform3fv(GetUniformLocation(name), 1, glm::value_ptr(value));
}

void Shader::SetVec4(const std::string& name, const glm::vec4& value) const {
    glUniform4fv(GetUniformLocation(name), 1, glm::value_ptr(value));
}

void Shader::SetMat4(const std::string& name, const glm::mat4& mat) const {
    glUniformMatrix4fv(GetUniformLocation(name), 1, GL_FALSE, glm::value_ptr(mat));
}

const char* Shader::GetDefaultVertexShader() {
    return R"(#version 460 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec3 aColor;
layout (location = 3) in vec2 aTexCoord;

out vec3 ourColor;
out vec3 Normal;
out vec2 TexCoord;

uniform mat4 model_matrix;
uniform mat4 view;
uniform mat4 projection;

void main()
{
    gl_Position = projection * view * model_matrix * vec4(aPos, 1.0f);
    ourColor = aColor;
    Normal = mat3(transpose(inverse(model_matrix))) * aNormal;
    TexCoord = aTexCoord;
}
)";
}

const char* Shader::GetDefaultFragmentShader() {
    return R"(#version 460 core
in vec3 ourColor;
in vec2 TexCoord;

out vec4 FragColor;

uniform vec4 customColor;
uniform bool useVertexColor;
uniform bool useTexture;
uniform sampler2D diffuseTexture;

void main()
{
    vec4 baseColor = useVertexColor ? vec4(ourColor, 1.0f) : customColor;
    if (useTexture) {
        vec4 texColor = texture(diffuseTexture, TexCoord);
        FragColor = texColor;
    } else {
        FragColor = baseColor;
    }
}
)";
}
