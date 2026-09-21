#include "Framebuffer.h"

Framebuffer::Framebuffer() = default;

Framebuffer::~Framebuffer() {
    Destroy();
}

bool Framebuffer::Create(int w, int h) {
    if (w <= 0 || h <= 0) return false;

    Destroy();
    width = w;
    height = h;

    // Create Framebuffer
    glGenFramebuffers(1, &fboId);
    glBindFramebuffer(GL_FRAMEBUFFER, fboId);

    // Create Color Texture
    glGenTextures(1, &textureColorId);
    glBindTexture(GL_TEXTURE_2D, textureColorId);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, textureColorId, 0);

    // Create Renderbuffer for Depth & Stencil
    glGenRenderbuffers(1, &rboDepthStencilId);
    glBindRenderbuffer(GL_RENDERBUFFER, rboDepthStencilId);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, rboDepthStencilId);

    // Verify status
    GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        LOG("[FBO Error] Framebuffer is not complete! Status: 0x{:X}", status);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return false;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);

    LOG("Framebuffer created successfully ({}x{}, FBO ID: {}, Tex ID: {})", width, height, fboId, textureColorId);
    return true;
}

void Framebuffer::Resize(int w, int h) {
    if (w <= 0 || h <= 0 || (w == width && h == height)) return;
    Create(w, h);
}

void Framebuffer::Bind() const {
    glBindFramebuffer(GL_FRAMEBUFFER, fboId);
    glViewport(0, 0, width, height);
}

void Framebuffer::Unbind() const {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Framebuffer::Destroy() {
    if (fboId != 0) {
        glDeleteFramebuffers(1, &fboId);
        fboId = 0;
    }
    if (textureColorId != 0) {
        glDeleteTextures(1, &textureColorId);
        textureColorId = 0;
    }
    if (rboDepthStencilId != 0) {
        glDeleteRenderbuffers(1, &rboDepthStencilId);
        rboDepthStencilId = 0;
    }
    width = 0;
    height = 0;
}
