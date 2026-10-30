#pragma once

#include <glad/glad.h>
#include <string>

class Texture {
public:
    Texture() = default;
    Texture(GLuint id, int width, int height, int bpp, const std::string& path = "", const std::string& format = "RGBA8");
    ~Texture();

    // Prevent accidental duplication of OpenGL texture ID
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    Texture(Texture&& other) noexcept;
    Texture& operator=(Texture&& other) noexcept;

    void Bind(unsigned int slot = 0) const;
    void Unbind() const;

    GLuint GetID() const { return id; }
    int GetWidth() const { return width; }
    int GetHeight() const { return height; }
    int GetBpp() const { return bpp; }
    const std::string& GetPath() const { return path; }
    const std::string& GetFormat() const { return format; }
    bool IsValid() const { return id != 0; }

private:
    GLuint id = 0;
    int width = 0;
    int height = 0;
    int bpp = 0;
    std::string path;
    std::string format;
};
