#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <string>
#include <unordered_map>
#include "Core/Globals.h"

class Shader {
public:
    Shader();
    ~Shader();

    bool LoadFromSource(const char* vertexSource, const char* fragmentSource);
    void Use() const;
    void Unuse() const;

    GLuint GetProgramID() const { return programID; }

    void SetBool(const std::string& name, bool value) const;
    void SetInt(const std::string& name, int value) const;
    void SetFloat(const std::string& name, float value) const;
    void SetVec3(const std::string& name, const glm::vec3& value) const;
    void SetVec4(const std::string& name, const glm::vec4& value) const;
    void SetMat4(const std::string& name, const glm::mat4& mat) const;

    static const char* GetDefaultVertexShader();
    static const char* GetDefaultFragmentShader();

private:
    GLint GetUniformLocation(const std::string& name) const;

    GLuint programID = 0;
    mutable std::unordered_map<std::string, GLint> uniformLocations;
};
