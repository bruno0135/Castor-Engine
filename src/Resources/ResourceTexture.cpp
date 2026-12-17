#include "Resources/ResourceTexture.h"
#include "Resources/TextureImporter.h"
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

        // En runtime solo se lee nuestro formato .ctex: el binario compilado en /Library
        // o, si el asset ya es un .ctex, el propio asset. DevIL solo se usa al importar.
        std::string source = libraryFile;
        if (source.empty() || !std::filesystem::exists(source)) {
            const bool assetIsCtex = std::filesystem::path(assetsFile).extension() == ".ctex";
            source = assetIsCtex ? assetsFile : std::string();
        }
        if (!source.empty()) {
            auto loaded = TextureImporter::Load(source, assetsFile);
            if (loaded && loaded->IsValid()) {
                SetTexture(loaded);
                return true;
            }
        }

        LOG("[ResourceTexture Error] '{}' has no compiled .ctex in Library (reimport the asset)", assetsFile);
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
