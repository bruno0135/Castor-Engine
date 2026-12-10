#pragma once

#include "Scene/Component.h"
#include "Renderer/Texture.h"
#include "Renderer/TextureLoader.h"
#include "Resources/UUID.h"
#include "Resources/ResourceTexture.h"
#include <glad/glad.h>
#include <memory>
#include <string>

class ComponentTexture : public Component {
public:
    ComponentTexture(GameObject* owner);
    ComponentTexture(GameObject* owner, std::shared_ptr<Texture> tex);
    ComponentTexture(GameObject* owner, std::shared_ptr<Castor::ResourceTexture> resourceTex);
    ComponentTexture(GameObject* owner, const std::string& filePath);
    ComponentTexture(GameObject* owner, GLuint textureID, int width, int height, const std::string& path = "");
    ~ComponentTexture() override;

    // Component lifecycle
    bool Init() override;
    void Update() override;
    bool CleanUp() override;

    // --- OpenGL Texture ID ---
    // Returns the currently active OpenGL texture ID (real or checkerboard based on useCheckerboard)
    GLuint GetActiveTextureID() const;
    GLuint GetTextureID() const { return GetActiveTextureID(); }
    GLuint GetID() const { return GetActiveTextureID(); }
    GLuint GetOriginalTextureID() const;

    // --- Metadata: File path & Resolution ---
    const std::string& GetPath() const { return path; }
    const std::string& GetTexturePath() const { return path; }
    void SetPath(const std::string& newPath) { path = newPath; }

    int GetWidth() const;
    int GetHeight() const;
    int GetOriginalWidth() const { return width; }
    int GetOriginalHeight() const { return height; }
    void SetResolution(int w, int h) { width = w; height = h; }

    // --- Checkerboard mode toggle ---
    bool useCheckerboard = false;
    bool IsUsingCheckerboard() const { return useCheckerboard; }
    void SetUseCheckerboard(bool use) { useCheckerboard = use; }
    void ToggleCheckerboard() { useCheckerboard = !useCheckerboard; }

    // --- Texture Assignment & Loading ---
    void SetTexture(std::shared_ptr<Texture> tex);
    void SetResource(std::shared_ptr<Castor::ResourceTexture> resTex);
    std::shared_ptr<Castor::ResourceTexture> GetResource() const { return resourceTexture; }
    Castor::UID GetResourceUID() const { return resourceUID; }
    bool LoadTexture(const std::string& filePath);
    void SetTextureData(GLuint inTextureId, int inWidth, int inHeight, const std::string& inPath = "");

    Texture* GetTexture() const { return texture.get(); }
    std::shared_ptr<Texture> GetTextureShared() const { return texture; }
    bool HasTexture() const;

    // --- Bind / Unbind for rendering ---
    void Bind(unsigned int slot = 0) const;
    void Unbind() const;

private:
    void ReleaseCurrentResource();
    void AssignTextureInternal(std::shared_ptr<Texture> tex);

    std::shared_ptr<Castor::ResourceTexture> resourceTexture;
    Castor::UID resourceUID = Castor::INVALID_UID;
    std::shared_ptr<Texture> texture;

    // Metadata & buffer storage
    GLuint textureID = 0;
    std::string path;
    int width = 0;
    int height = 0;
};
