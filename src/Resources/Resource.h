#pragma once

#include "Resources/UUID.h"
#include <cstdint>
#include <string>

namespace Castor {

    enum class ResourceType {
        Unknown = 0,
        Mesh,
        Texture,
        Model
    };

    class Resource {
    public:
        Resource(UID uid, ResourceType type);
        virtual ~Resource() = default;

        Resource(const Resource&) = delete;
        Resource& operator=(const Resource&) = delete;

        UID GetUID() const { return uid; }
        ResourceType GetType() const { return type; }
        const char* GetTypeString() const;

        const std::string& GetName() const { return name; }
        void SetName(const std::string& n) { name = n; }

        const std::string& GetAssetsFile() const { return assetsFile; }
        void SetAssetsFile(const std::string& path) { assetsFile = path; }

        const std::string& GetLibraryFile() const { return libraryFile; }
        void SetLibraryFile(const std::string& path) { libraryFile = path; }

        // Reference counting
        uint32_t GetReferenceCount() const { return referenceCount; }
        void IncrementReference() { ++referenceCount; }
        void DecrementReference() {
            if (referenceCount > 0) {
                --referenceCount;
            }
        }

        // Memory lifecycle
        virtual bool IsLoadedInMemory() const = 0;
        virtual bool LoadInMemory() = 0;
        virtual void UnloadFromMemory() = 0;

    protected:
        UID uid = INVALID_UID;
        ResourceType type = ResourceType::Unknown;
        std::string name;
        std::string assetsFile;
        std::string libraryFile;
        uint32_t referenceCount = 0;
    };

} // namespace Castor
