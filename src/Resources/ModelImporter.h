#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

struct LoadedModel;

namespace Castor {

    struct AssetMeta;

    struct ModelExportInfo {
        std::string modelFilePath;
        std::vector<std::string> meshFilePaths;
        std::string textureFilePath;
    };

    // Custom Binary Model Format (.cmodel)
    // Stores a lightweight binary manifest referencing exported .cmesh files, .ctex texture, and node hierarchy,
    // allowing models to be loaded at runtime without Assimp or DevIL.
    class ModelImporter {
    public:
        static constexpr uint32_t MAGIC   = 0x4C444D43u; // 'C','M','D','L' (little-endian)
        static constexpr uint32_t VERSION = 1u;

        // Import an FBX/OBJ/etc. via Assimp and export .cmesh + .ctex + .cmodel to outputDir
        static bool ExportFromAssimp(const std::string& sourceModelPath,
                                     const std::string& outputDir,
                                     bool flipUVs = false,
                                     ModelExportInfo* outInfo = nullptr);

        // Compile model asset into Library/ using .meta import options and persistent sub-mesh UUIDs
        static bool ExportWithMeta(AssetMeta& meta,
                                   const std::string& libraryRoot,
                                   const std::string& resolvedDiffuseCtex = "");

        // Save an already-loaded model + relative/output mesh & texture paths into .cmodel
        static bool Save(const LoadedModel& model,
                         const std::vector<std::string>& meshFileNames,
                         const std::string& textureFileName,
                         const std::string& outputCmodelPath);

        // Load a .cmodel (along with its .cmesh meshes and .ctex texture) directly from binary (no Assimp/DevIL!)
        static std::shared_ptr<LoadedModel> Load(const std::string& cmodelPath, bool instantiateInScene = true);

        // Quickly validate header magic & version
        static bool IsValid(const std::string& filePath);
    };

} // namespace Castor
