#pragma once

#include "Scene/Component.h"
#include "Renderer/Texture.h"
#include "Renderer/TextureLoader.h"
#include <memory>
#include <string>

class ComponentTexture : public Component {
public:
    ComponentTexture(GameObject* owner);
    ~ComponentTexture() override = default;

    void Update() override;

    // --- Texture assignment ---
    void SetTexture(std::shared_ptr<Texture> tex);
    void LoadTexture(const std::string& path);
    void UseCheckerboard();

    Texture* GetTexture() const { return texture.get(); }
    std::shared_ptr<Texture> GetTextureShared() const { return texture; }
    bool HasTexture() const { return texture != nullptr && texture->IsValid(); }

    // --- Bind/Unbind for rendering ---
    void Bind(unsigned int slot = 0) const;
    void Unbind() const;

    // --- State ---
    bool useCheckerboard = false;

    // --- Info ---
    std::string GetTexturePath() const;
    int GetWidth() const;
    int GetHeight() const;

private:
    std::shared_ptr<Texture> texture;
};
