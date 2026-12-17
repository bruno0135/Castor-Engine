#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

struct LoadedModel;

namespace Castor {

    struct AssetMeta;
    struct ModelImportOptions;

    struct ModelExportInfo {
        std::string modelFilePath;
        std::vector<std::string> meshFilePaths;
        std::string textureFilePath;               // Primera textura exportada (compatibilidad)
        std::vector<std::string> textureFilePaths; // Todas las texturas referenciadas por el modelo
    };

    // Dada la ruta de una textura en /Assets, devuelve su binario .ctex en /Library (o "" si no existe)
    using TextureLibraryResolver = std::function<std::string(const std::string& textureAssetPath)>;

    // Custom Binary Model Format (.cmodel)
    // Manifiesto binario con: rutas a los .cmesh, rutas a los .ctex, textura asignada a cada malla
    // (material) y la jerarquia de nodos con sus transformaciones locales.
    // Permite cargar el modelo en runtime sin Assimp ni DevIL.
    //
    // Version 1: una unica textura para todo el modelo (se sigue pudiendo leer).
    // Version 2: lista de texturas + indice de textura por malla + tipo de nodo (malla/camara/luz).
    class ModelImporter {
    public:
        static constexpr uint32_t MAGIC   = 0x4C444D43u; // 'C','M','D','L' (little-endian)
        static constexpr uint32_t VERSION = 2u;

        // Importa un FBX/OBJ/etc. con Assimp y exporta .cmesh + .ctex + .cmodel en outputDir
        static bool ExportFromAssimp(const std::string& sourceModelPath,
                                     const std::string& outputDir,
                                     bool flipUVs = false,
                                     ModelExportInfo* outInfo = nullptr);

        // Compila un modelo de /Assets en /Library usando las opciones del .meta y UUIDs persistentes
        // para las sub-mallas. resolveTexture permite reutilizar los .ctex ya compilados de /Assets.
        static bool ExportWithMeta(AssetMeta& meta,
                                   const std::string& libraryRoot,
                                   const TextureLibraryResolver& resolveTexture = {});

        // Guarda un modelo ya procesado en un .cmodel
        static bool Save(const LoadedModel& model,
                         const std::vector<std::string>& meshFileNames,
                         const std::vector<std::string>& textureFileNames,
                         const std::vector<int32_t>& meshTextureIndices,
                         const std::string& outputCmodelPath);

        // Carga un .cmodel (y sus .cmesh / .ctex) desde binario, sin Assimp ni DevIL.
        // Si instantiateInScene es true crea la jerarquia de GameObjects bajo el root de la escena.
        static std::shared_ptr<LoadedModel> Load(const std::string& cmodelPath, bool instantiateInScene = true);

        // Comprueba rapidamente la cabecera (magic + version soportada)
        static bool IsValid(const std::string& filePath);
        // Version del fichero .cmodel (0 si no es valido)
        static uint32_t GetFileVersion(const std::string& filePath);
    };

} // namespace Castor
