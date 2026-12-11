#pragma once

#include "Resources/UUID.h"
#include "Resources/Resource.h"
#include "Resources/TextureImporter.h"
#include <cstdint>
#include <string>
#include <vector>

namespace Castor {

    struct ModelImportOptions {
        float importScale          = 1.0f;
        bool flipUVs               = false;
        bool genSmoothNormals      = true;
        bool joinIdenticalVertices = true;
        bool importTextures        = true;
    };

    struct SubMeshMeta {
        UID uid = INVALID_UID;
        std::string name;
        std::string libraryFile;
    };

    struct AssetMeta {
        uint32_t version = 1;
        UID uid = INVALID_UID;
        ResourceType type = ResourceType::Unknown;
        std::string assetPath;
        std::string libraryFile;
        int64_t sourceTimestamp = 0;

        TextureImportOptions textureOptions;
        ModelImportOptions modelOptions;
        std::vector<SubMeshMeta> subMeshes;

        bool IsValid() const { return uid != INVALID_UID && type != ResourceType::Unknown; }
    };

    class AssetMetaSerializer {
    public:
        static std::string GetMetaPath(const std::string& assetPath);
        static int64_t GetFileTimestamp(const std::string& filePath);
        static ResourceType DetectAssetType(const std::string& filePath);

        static bool Save(const AssetMeta& meta, const std::string& metaFilePath);
        static bool Load(const std::string& metaFilePath, AssetMeta& outMeta);
    };

} // namespace Castor
