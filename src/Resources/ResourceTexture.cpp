#include "Resources/ResourceTexture.h"
#include "Resources/TextureImporter.h"
#include "Renderer/TextureLoader.h"
#include "Core/Globals.h"
#include <filesystem>

namespace Castor {

    ResourceTexture::ResourceTexture(UID uid)
        : Resource(uid, ResourceType::Texture) {
    }

    ResourceTexture::~ResourceTexture() {
        UnloadFromMemory();
    }

    bool ResourceTexture::IsLoadedInMemory() const {
        return texture != nullptr && texture->IsValid();
    }

    void ResourceTexture::SetTexture(std::shared_ptr<Texture> tex) {
        texture = std::move(tex);
        if (texture && texture->IsValid()) {
            cachedWidth = texture->GetWidth();
            cachedHeight = texture->GetHeight();
            cachedBpp = texture->GetBpp();
            if (name.empty() && !texture->GetPath().empty()) {
                name = std::filesystem::path(texture->GetPath()).filename().string();
            }
        }
    }

    bool ResourceTexture::LoadInMemory() {
        if (IsLoadedInMemory()) {
            return true;
        }

        // 1. Prefer custom binary .ctex from Library (zero DevIL overhead)
        if (!libraryFile.empty() && std::filesystem::exists(libraryFile)) {
            auto loaded = TextureImporter::Load(libraryFile, assetsFile);
            if (loaded && loaded->IsValid()) {
                SetTexture(loaded);
                return true;
            }
        }

        // 2. Fallback to Assets file (.ctex or PNG/TGA/DDS/JPG via DevIL)
        if (!assetsFile.empty() && std::filesystem::exists(assetsFile)) {
            auto loaded = TextureLoader::LoadTexture(assetsFile);
            if (loaded && loaded->IsValid()) {
                SetTexture(loaded);
                return true;
            }
        }

        return false;
    }

    void ResourceTexture::UnloadFromMemory() {
        if (texture) {
            cachedWidth = texture->GetWidth();
            cachedHeight = texture->GetHeight();
            cachedBpp = texture->GetBpp();
            texture.reset();
            LOG("[ResourceTexture] Unloaded texture '{}' (UID: {}) from GPU memory.",
                name.empty() ? assetsFile : name, UUID::ToHexString(uid));
        }
    }

} // namespace Castor
