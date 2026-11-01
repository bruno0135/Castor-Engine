#include "ComponentTexture.h"
#include "Core/Globals.h"

ComponentTexture::ComponentTexture(GameObject* owner)
    : Component(owner, ComponentType::Texture) {
}

void ComponentTexture::Update() {
    // Nothing to update per-frame currently
}

void ComponentTexture::SetTexture(std::shared_ptr<Texture> tex) {
    texture = std::move(tex);
    useCheckerboard = false;
    if (texture && texture->IsValid()) {
        LOG("[ComponentTexture] Texture set: '{}' ({}x{}, {})",
            texture->GetPath(), texture->GetWidth(), texture->GetHeight(), texture->GetFormat());
    }
}

void ComponentTexture::LoadTexture(const std::string& path) {
    auto tex = TextureLoader::LoadTexture(path);
    if (tex && tex->IsValid()) {
        texture = tex;
        useCheckerboard = false;
        LOG("[ComponentTexture] Loaded texture from '{}' -> GL ID {}", path, tex->GetID());
    } else {
        LOG("[ComponentTexture] ERROR: Failed to load texture from '{}'", path);
    }
}

void ComponentTexture::UseCheckerboard() {
    texture = TextureLoader::GetCheckerboardTexture();
    useCheckerboard = true;
    LOG("[ComponentTexture] Using procedural checkerboard texture");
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
    }
}

void ComponentTexture::Unbind() const {
    if (texture) {
        texture->Unbind();
    }
}

std::string ComponentTexture::GetTexturePath() const {
    if (useCheckerboard) return "Procedural Checkerboard";
    if (texture) return texture->GetPath();
    return "(ninguna)";
}

int ComponentTexture::GetWidth() const {
    if (texture) return texture->GetWidth();
    return 0;
}

int ComponentTexture::GetHeight() const {
    if (texture) return texture->GetHeight();
    return 0;
}
