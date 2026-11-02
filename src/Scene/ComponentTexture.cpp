#include "ComponentTexture.h"
#include "Core/Globals.h"

ComponentTexture::ComponentTexture(GameObject* owner)
    : Component(owner, ComponentType::Texture) {
}

ComponentTexture::ComponentTexture(GameObject* owner, std::shared_ptr<Texture> tex)
    : Component(owner, ComponentType::Texture) {
    SetTexture(std::move(tex));
}

ComponentTexture::ComponentTexture(GameObject* owner, const std::string& filePath)
    : Component(owner, ComponentType::Texture) {
    LoadTexture(filePath);
}

ComponentTexture::ComponentTexture(GameObject* owner, GLuint textureID, int width, int height, const std::string& path)
    : Component(owner, ComponentType::Texture) {
    SetTextureData(textureID, width, height, path);
}

bool ComponentTexture::Init() {
    return true;
}

void ComponentTexture::Update() {
    // No per-frame work required
}

bool ComponentTexture::CleanUp() {
    texture.reset();
    textureID = 0;
    path.clear();
    width = 0;
    height = 0;
    useCheckerboard = false;
    return true;
}

void ComponentTexture::SetTexture(std::shared_ptr<Texture> tex) {
    texture = std::move(tex);
    if (texture && texture->IsValid()) {
        textureID = texture->GetID();
        path = texture->GetPath();
        width = texture->GetWidth();
        height = texture->GetHeight();
        LOG("[ComponentTexture] Texture assigned: '{}' ({}x{}, ID: {})",
            path, width, height, textureID);
    } else {
        textureID = 0;
        path.clear();
        width = 0;
        height = 0;
    }
}

bool ComponentTexture::LoadTexture(const std::string& filePath) {
    auto tex = TextureLoader::LoadTexture(filePath);
    if (tex && tex->IsValid()) {
        SetTexture(tex);
        return true;
    }
    LOG("[ComponentTexture] ERROR: Failed to load texture from '{}'", filePath);
    return false;
}

void ComponentTexture::SetTextureData(GLuint inTextureId, int inWidth, int inHeight, const std::string& inPath) {
    texture.reset();
    textureID = inTextureId;
    width = inWidth;
    height = inHeight;
    path = inPath;
}

GLuint ComponentTexture::GetActiveTextureID() const {
    if (useCheckerboard) {
        auto checker = TextureLoader::GetCheckerboardTexture();
        if (checker && checker->IsValid()) {
            return checker->GetID();
        }
    }
    if (texture && texture->IsValid()) {
        return texture->GetID();
    }
    return textureID;
}

GLuint ComponentTexture::GetOriginalTextureID() const {
    if (texture && texture->IsValid()) {
        return texture->GetID();
    }
    return textureID;
}

int ComponentTexture::GetWidth() const {
    if (useCheckerboard) {
        auto checker = TextureLoader::GetCheckerboardTexture();
        if (checker && checker->IsValid()) {
            return checker->GetWidth();
        }
    }
    if (texture && texture->IsValid()) {
        return texture->GetWidth();
    }
    return width;
}

int ComponentTexture::GetHeight() const {
    if (useCheckerboard) {
        auto checker = TextureLoader::GetCheckerboardTexture();
        if (checker && checker->IsValid()) {
            return checker->GetHeight();
        }
    }
    if (texture && texture->IsValid()) {
        return texture->GetHeight();
    }
    return height;
}

bool ComponentTexture::HasTexture() const {
    if (useCheckerboard) return true;
    if (texture && texture->IsValid()) return true;
    return textureID != 0;
}

void ComponentTexture::Bind(unsigned int slot) const {
    if (!IsActive()) return;

    if (useCheckerboard) {
        auto checker = TextureLoader::GetCheckerboardTexture();
        if (checker && checker->IsValid()) {
            checker->Bind(slot);
        }
    } else if (texture && texture->IsValid()) {
        texture->Bind(slot);
    } else if (textureID != 0) {
        glActiveTexture(GL_TEXTURE0 + slot);
        glBindTexture(GL_TEXTURE_2D, textureID);
    }
}

void ComponentTexture::Unbind() const {
    if (useCheckerboard) {
        auto checker = TextureLoader::GetCheckerboardTexture();
        if (checker && checker->IsValid()) {
            checker->Unbind();
        }
    } else if (texture && texture->IsValid()) {
        texture->Unbind();
    } else if (textureID != 0) {
        glBindTexture(GL_TEXTURE_2D, 0);
    }
}
