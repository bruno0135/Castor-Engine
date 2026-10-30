#include "Texture.h"

Texture::Texture(GLuint id, int width, int height, int bpp, const std::string& path, const std::string& format)
    : id(id), width(width), height(height), bpp(bpp), path(path), format(format) {}

Texture::~Texture() {
    if (id != 0) {
        glDeleteTextures(1, &id);
        id = 0;
    }
}

Texture::Texture(Texture&& other) noexcept
    : id(other.id), width(other.width), height(other.height), bpp(other.bpp),
      path(std::move(other.path)), format(std::move(other.format)) {
    other.id = 0;
    other.width = 0;
    other.height = 0;
    other.bpp = 0;
}

Texture& Texture::operator=(Texture&& other) noexcept {
    if (this != &other) {
        if (id != 0) {
            glDeleteTextures(1, &id);
        }
        id = other.id;
        width = other.width;
        height = other.height;
        bpp = other.bpp;
        path = std::move(other.path);
        format = std::move(other.format);

        other.id = 0;
        other.width = 0;
        other.height = 0;
        other.bpp = 0;
    }
    return *this;
}

void Texture::Bind(unsigned int slot) const {
    if (id != 0) {
        glActiveTexture(GL_TEXTURE0 + slot);
        glBindTexture(GL_TEXTURE_2D, id);
    }
}

void Texture::Unbind() const {
    glBindTexture(GL_TEXTURE_2D, 0);
}
