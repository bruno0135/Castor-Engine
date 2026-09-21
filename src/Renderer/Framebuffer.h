#pragma once

#include <glad/glad.h>
#include "Core/Globals.h"

class Framebuffer {
public:
    Framebuffer();
    ~Framebuffer();

    bool Create(int width, int height);
    void Destroy();
    void Resize(int width, int height);

    void Bind() const;
    void Unbind() const;

    GLuint GetTextureID() const { return textureColorId; }
    GLuint GetFBO() const { return fboId; }
    int GetWidth() const { return width; }
    int GetHeight() const { return height; }

private:
    GLuint fboId = 0;
    GLuint textureColorId = 0;
    GLuint rboDepthStencilId = 0;
    int width = 0;
    int height = 0;
};
