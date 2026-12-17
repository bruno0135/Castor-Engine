#pragma once

#include "Resources/UUID.h"
#include "Resources/Resource.h"
#include "Resources/TextureImporter.h"
#include <cstdint>
#include <string>
#include <vector>

namespace Castor {

    // Conversion de ejes al importar un modelo (el motor usa Y hacia arriba)
    enum class ModelAxisConversion : int {
        None     = 0, // Tal como viene en el fichero
        ZUpToYUp = 1, // Modelo con Z arriba (3ds Max, Blender...): rota -90 grados en X
        YUpToZUp = 2  // Rota +90 grados en X
    };

    struct ModelImportOptions {
        float importScale          = 1.0f;  // Escala global (se aplica al nodo raiz)
        ModelAxisConversion axisConversion = ModelAxisConversion::None;
        bool ignoreCameras         = true;  // No crear GameObjects para las camaras del fichero
        bool ignoreLights          = true;  // No crear GameObjects para las luces del fichero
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
