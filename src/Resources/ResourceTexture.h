#pragma once

#include "Resources/Resource.h"
#include "Renderer/Texture.h"
#include <memory>

namespace Castor {

    class ResourceTexture : public Resource {
    public:
        explicit ResourceTexture(UID uid);
        ~ResourceTexture() override;

        bool IsLoadedInMemory() const override;
        bool LoadInMemory() override;
        void UnloadFromMemory() override;

        std::shared_ptr<Texture> GetTexture() const { return texture; }
        void SetTexture(std::shared_ptr<Texture> tex);

        int GetWidth() const { return texture ? texture->GetWidth() : cachedWidth; }
        int GetHeight() const { return texture ? texture->GetHeight() : cachedHeight; }
        int GetBpp() const { return texture ? texture->GetBpp() : cachedBpp; }
        GLuint GetGLID() const { return texture ? texture->GetID() : 0; }

    private:
        std::shared_ptr<Texture> texture;
        int cachedWidth = 0;
        int cachedHeight = 0;
        int cachedBpp = 0;
    };

} // namespace Castor
