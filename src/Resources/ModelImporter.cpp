#include "Resources/ModelImporter.h"
#include "Resources/AssetMeta.h"
#include "Resources/MeshImporter.h"
#include "Resources/TextureImporter.h"
#include "Modules/ModuleModelLoader.h"
#include "Modules/ModuleRender.h"
#include "Modules/ModuleScene.h"
#include "Modules/ModuleResources.h"
#include "Core/Application.h"
#include "Core/Globals.h"
#include "Scene/GameObject.h"
#include "Scene/ComponentTransform.h"
#include "Scene/ComponentMesh.h"
#include "Scene/ComponentTexture.h"
#include "Scene/CameraComponent.h"

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <assimp/config.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <format>
#include <fstream>
#include <unordered_map>
#include <unordered_set>

namespace Castor {

    namespace {
        #pragma pack(push, 1)
        struct ModelBinaryHeader {
            uint32_t magic = ModelImporter::MAGIC;
            uint32_t version = ModelImporter::VERSION;
            uint32_t modelNameLength = 0;
            uint32_t textureField = 0; // v1: longitud de la ruta de la textura | v2: numero de texturas
            uint32_t numMeshes = 0;
        };
        #pragma pack(pop)

        static_assert(sizeof(ModelBinaryHeader) == 20, "ModelBinaryHeader must remain 20 bytes");

        constexpr uint32_t MAX_STRING = 4096;
        constexpr uint32_t MAX_ITEMS  = 65536;

        std::string SanitizeFileComponent(std::string s) {
            for (char& c : s) {
                if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' ||
                    c == '"' || c == '<' || c == '>' || c == '|') {
                    c = '_';
                }
            }
            return s.empty() ? "Unnamed" : s;
        }

        void WriteString(std::ofstream& file, const std::string& str) {
            const uint32_t len = static_cast<uint32_t>(str.size());
            file.write(reinterpret_cast<const char*>(&len), sizeof(len));
            if (len > 0) {
                file.write(str.data(), len);
            }
        }

        bool ReadString(std::ifstream& file, std::string& outStr, uint32_t maxLen = MAX_STRING) {
            uint32_t len = 0;
            file.read(reinterpret_cast<char*>(&len), sizeof(len));
            if (!file || len > maxLen) return false;
            outStr.clear();
            if (len > 0) {
                outStr.resize(len);
                file.read(outStr.data(), len);
                if (!file) return false;
            }
            return true;
        }

        template<typename T>
        void WritePod(std::ofstream& file, const T& value) {
            file.write(reinterpret_cast<const char*>(&value), sizeof(T));
        }

        template<typename T>
        bool ReadPod(std::ifstream& file, T& value) {
            file.read(reinterpret_cast<char*>(&value), sizeof(T));
            return static_cast<bool>(file);
        }

        // ------------------------------------------------------------------
        // Jerarquia de nodos en binario
        // ------------------------------------------------------------------
        void WriteModelNode(std::ofstream& file, const ModelNode& node) {
            WriteString(file, node.name);
            file.write(reinterpret_cast<const char*>(glm::value_ptr(node.transform)), 16 * sizeof(float));

            const uint32_t numMeshIdx = static_cast<uint32_t>(node.meshIndices.size());
            WritePod(file, numMeshIdx);
            for (unsigned int idx : node.meshIndices) {
                WritePod(file, static_cast<uint32_t>(idx));
            }

            // v2: tipo de nodo y parametros de camara
            WritePod(file, static_cast<uint8_t>(node.type));
            WritePod(file, node.cameraFovDegrees);
            WritePod(file, node.cameraNear);
            WritePod(file, node.cameraFar);

            const uint32_t numChildren = static_cast<uint32_t>(node.children.size());
            WritePod(file, numChildren);
            for (const auto& child : node.children) {
                WriteModelNode(file, child);
            }
        }

        bool ReadModelNode(std::ifstream& file, ModelNode& outNode, uint32_t version) {
            if (!ReadString(file, outNode.name)) return false;

            float matData[16] = {};
            file.read(reinterpret_cast<char*>(matData), sizeof(matData));
            if (!file) return false;
            outNode.transform = glm::make_mat4(matData);

            uint32_t numMeshIdx = 0;
            if (!ReadPod(file, numMeshIdx) || numMeshIdx > MAX_ITEMS) return false;
            outNode.meshIndices.resize(numMeshIdx);
            for (uint32_t i = 0; i < numMeshIdx; ++i) {
                uint32_t idx = 0;
                if (!ReadPod(file, idx)) return false;
                outNode.meshIndices[i] = idx;
            }

            if (version >= 2) {
                uint8_t type = 0;
                if (!ReadPod(file, type) || !ReadPod(file, outNode.cameraFovDegrees) ||
                    !ReadPod(file, outNode.cameraNear) || !ReadPod(file, outNode.cameraFar)) {
                    return false;
                }
                outNode.type = (type <= static_cast<uint8_t>(ModelNodeType::Light))
                    ? static_cast<ModelNodeType>(type) : ModelNodeType::Empty;
            }

            uint32_t numChildren = 0;
            if (!ReadPod(file, numChildren) || numChildren > MAX_ITEMS) return false;
            outNode.children.resize(numChildren);
            for (uint32_t i = 0; i < numChildren; ++i) {
                if (!ReadModelNode(file, outNode.children[i], version)) return false;
            }
            return true;
        }

        // ------------------------------------------------------------------
        // Importacion con Assimp
        // ------------------------------------------------------------------
        glm::mat4 ToGlm(const aiMatrix4x4& t) {
            return glm::mat4(
                t.a1, t.b1, t.c1, t.d1,
                t.a2, t.b2, t.c2, t.d2,
                t.a3, t.b3, t.c3, t.d3,
                t.a4, t.b4, t.c4, t.d4
            );
        }

        const aiScene* ReadScene(Assimp::Importer& importer, const std::string& path, const ModelImportOptions& options) {
            // Sin nodos auxiliares "$AssimpFbx$" (pivotes de 3ds Max): una transformacion por nodo
            importer.SetPropertyBool(AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS, false);
            // Solo triangulos: las mallas de lineas o puntos no se pueden dibujar como geometria
            importer.SetPropertyInteger(AI_CONFIG_PP_SBP_REMOVE, aiPrimitiveType_POINT | aiPrimitiveType_LINE);

            unsigned int flags = aiProcess_Triangulate | aiProcess_SortByPType | aiProcess_ImproveCacheLocality;
            if (options.genSmoothNormals)      flags |= aiProcess_GenSmoothNormals;
            if (options.joinIdenticalVertices) flags |= aiProcess_JoinIdenticalVertices;
            if (options.flipUVs)               flags |= aiProcess_FlipUVs;
            return importer.ReadFile(path, flags);
        }

        // Matriz extra del nodo raiz: conversion de ejes y escala global
        glm::mat4 RootImportMatrix(const ModelImportOptions& options) {
            glm::mat4 m(1.0f);
            switch (options.axisConversion) {
                case ModelAxisConversion::ZUpToYUp:
                    m = glm::rotate(m, glm::radians(-90.0f), glm::vec3(1.0f, 0.0f, 0.0f));
                    break;
                case ModelAxisConversion::YUpToZUp:
                    m = glm::rotate(m, glm::radians(90.0f), glm::vec3(1.0f, 0.0f, 0.0f));
                    break;
                case ModelAxisConversion::None:
                    break;
            }
            const float s = (options.importScale > 0.0f) ? options.importScale : 1.0f;
            return glm::scale(m, glm::vec3(s));
        }

        // Nombre base de un nodo: sin sufijos de Assimp ni ".Target" (objetivo de camaras/focos de 3ds Max)
        std::string BaseNodeName(std::string name) {
            const size_t helper = name.find("_$AssimpFbx$");
            if (helper != std::string::npos) name.resize(helper);
            const std::string target = ".Target";
            if (name.size() > target.size() && name.compare(name.size() - target.size(), target.size(), target) == 0) {
                name.resize(name.size() - target.size());
            }
            return name;
        }

        struct NodeConversionContext {
            const aiScene* scene = nullptr;
            const ModelImportOptions* options = nullptr;
            const std::vector<int32_t>* meshRemap = nullptr; // indice Assimp -> indice en el .cmodel (-1 = descartada)
            std::unordered_map<std::string, const aiCamera*> cameras;
            std::unordered_set<std::string> lights;
            std::unordered_map<std::string, const aiNode*> nodesByName;
        };

        void CollectNodesByName(const aiNode* node, std::unordered_map<std::string, const aiNode*>& out) {
            if (!node) return;
            out.emplace(node->mName.C_Str(), node);
            for (unsigned int i = 0; i < node->mNumChildren; ++i) {
                CollectNodesByName(node->mChildren[i], out);
            }
        }

        glm::mat4 NodeWorldMatrix(const aiNode* node) {
            glm::mat4 world(1.0f);
            for (const aiNode* n = node; n; n = n->mParent) {
                world = ToGlm(n->mTransformation) * world;
            }
            return world;
        }

        void ApplyCamera(const aiCamera* cam, const aiNode* aiNodePtr, ModelNode& node, const NodeConversionContext& ctx) {
            node.type = ModelNodeType::Camera;
            // Assimp guarda la mitad del FOV horizontal en radianes
            const float aspect = (cam->mAspect > 0.0f) ? cam->mAspect : (16.0f / 9.0f);
            const float halfH = (cam->mHorizontalFOV > 0.0f) ? cam->mHorizontalFOV : glm::radians(30.0f);
            const float vertical = 2.0f * std::atan(std::tan(halfH) / aspect);
            node.cameraFovDegrees = std::clamp(glm::degrees(vertical), 1.0f, 179.0f);
            node.cameraNear = (cam->mClipPlaneNear > 0.0f) ? cam->mClipPlaneNear : 0.1f;
            node.cameraFar = (cam->mClipPlaneFar > node.cameraNear) ? cam->mClipPlaneFar : 1000.0f;

            const glm::mat4 world = NodeWorldMatrix(aiNodePtr);
            const glm::mat4 parentWorld = aiNodePtr->mParent ? NodeWorldMatrix(aiNodePtr->mParent) : glm::mat4(1.0f);
            const glm::vec3 camPos = glm::vec3(world * glm::vec4(cam->mPosition.x, cam->mPosition.y, cam->mPosition.z, 1.0f));

            // Direccion de vista en mundo: hacia el nodo objetivo "<camara>.Target" (camaras con objetivo de
            // 3ds Max, cuya orientacion no esta en el nodo) o, si no hay objetivo, mLookAt del espacio del nodo
            glm::vec3 forward(0.0f);
            auto target = ctx.nodesByName.find(node.name + ".Target");
            if (target != ctx.nodesByName.end()) {
                forward = glm::vec3(NodeWorldMatrix(target->second)[3]) - camPos;
            } else {
                forward = glm::vec3(world * glm::vec4(cam->mLookAt.x, cam->mLookAt.y, cam->mLookAt.z, 0.0f));
            }
            if (glm::length(forward) < 1e-5f) return;
            forward = glm::normalize(forward);

            glm::vec3 up(0.0f, 1.0f, 0.0f);
            if (std::abs(glm::dot(forward, up)) > 0.999f) up = glm::vec3(0.0f, 0.0f, 1.0f);
            const glm::vec3 right = glm::normalize(glm::cross(forward, up));
            up = glm::cross(right, forward);

            // Las camaras del motor miran hacia -Z local
            glm::mat4 camWorld(1.0f);
            camWorld[0] = glm::vec4(right, 0.0f);
            camWorld[1] = glm::vec4(up, 0.0f);
            camWorld[2] = glm::vec4(-forward, 0.0f);
            camWorld[3] = glm::vec4(camPos, 1.0f);
            node.transform = glm::inverse(parentWorld) * camWorld;
        }

        // Convierte el arbol de Assimp. Devuelve false si el nodo no aporta nada (se descarta):
        // ni mallas, ni camara/luz importada, ni hijos utiles.
        bool ConvertAiNode(const aiNode* node, ModelNode& outNode, NodeConversionContext& ctx, bool isRoot) {
            if (!node) return false;
            outNode.name = node->mName.C_Str();
            outNode.transform = ToGlm(node->mTransformation);

            outNode.meshIndices.clear();
            for (unsigned int i = 0; i < node->mNumMeshes; ++i) {
                const unsigned int aiIdx = node->mMeshes[i];
                if (aiIdx < ctx.meshRemap->size() && (*ctx.meshRemap)[aiIdx] >= 0) {
                    outNode.meshIndices.push_back(static_cast<unsigned int>((*ctx.meshRemap)[aiIdx]));
                }
            }

            const std::string baseName = BaseNodeName(outNode.name);
            if (!ctx.options->ignoreCameras && baseName == outNode.name) {
                auto it = ctx.cameras.find(outNode.name);
                if (it != ctx.cameras.end()) ApplyCamera(it->second, node, outNode, ctx);
            }
            if (!ctx.options->ignoreLights && outNode.type == ModelNodeType::Empty &&
                baseName == outNode.name && ctx.lights.count(outNode.name)) {
                outNode.type = ModelNodeType::Light;
            }

            outNode.children.clear();
            outNode.children.reserve(node->mNumChildren);
            for (unsigned int i = 0; i < node->mNumChildren; ++i) {
                ModelNode child;
                if (ConvertAiNode(node->mChildren[i], child, ctx, false)) {
                    outNode.children.push_back(std::move(child));
                }
            }

            const bool useful = isRoot || !outNode.meshIndices.empty() || !outNode.children.empty() ||
                                outNode.type != ModelNodeType::Empty;
            return useful;
        }

        void BuildModelHierarchy(const aiScene* scene, const ModelImportOptions& options,
                                 const std::vector<int32_t>& meshRemap, LoadedModel& outModel) {
            NodeConversionContext ctx;
            ctx.scene = scene;
            ctx.options = &options;
            ctx.meshRemap = &meshRemap;
            for (unsigned int i = 0; i < scene->mNumCameras; ++i) {
                ctx.cameras[scene->mCameras[i]->mName.C_Str()] = scene->mCameras[i];
            }
            for (unsigned int i = 0; i < scene->mNumLights; ++i) {
                ctx.lights.insert(scene->mLights[i]->mName.C_Str());
            }
            CollectNodesByName(scene->mRootNode, ctx.nodesByName);

            ConvertAiNode(scene->mRootNode, outModel.rootNode, ctx, true);
            outModel.rootNode.transform = RootImportMatrix(options) * outModel.rootNode.transform;
        }

        // Busca en disco la textura difusa de un material (las rutas del FBX suelen ser de otro equipo)
        std::filesystem::path FindMaterialTexture(const aiMaterial* material, const std::filesystem::path& modelDir) {
            aiString texPath;
            if (!material || material->GetTexture(aiTextureType_DIFFUSE, 0, &texPath) != AI_SUCCESS) {
                return {};
            }
            std::string raw = texPath.C_Str();
            if (raw.empty() || raw[0] == '*') return {}; // texturas embebidas: no soportadas
            std::replace(raw.begin(), raw.end(), '\\', '/');

            const std::filesystem::path tp(raw);
            const std::filesystem::path fileName = tp.filename();
            const std::filesystem::path candidates[] = {
                modelDir / tp,
                modelDir / fileName,
                modelDir / "Textures" / fileName,
                modelDir / "textures" / fileName,
            };
            std::error_code ec;
            for (const auto& c : candidates) {
                if (std::filesystem::is_regular_file(c, ec)) {
                    return c.lexically_normal();
                }
            }
            return {};
        }

        // Exporta las mallas a .cmesh y las texturas de los materiales. Comun a los dos exportadores.
        struct ExportedGeometry {
            std::vector<std::string> meshFiles;          // Rutas guardadas en el .cmodel
            std::vector<std::string> meshFullPaths;
            std::vector<std::string> meshNames;
            std::vector<int32_t> meshRemap;              // Indice Assimp -> indice exportado
            std::vector<std::string> textureFiles;       // Rutas guardadas en el .cmodel
            std::vector<std::string> textureFullPaths;
            std::vector<int32_t> meshTextureIndices;     // Por malla exportada
        };

    } // namespace

    // ======================================================================
    // Exportacion
    // ======================================================================
    bool ModelImporter::ExportFromAssimp(const std::string& sourceModelPath,
                                         const std::string& outputDir,
                                         bool flipUVs,
                                         ModelExportInfo* outInfo) {
        if (!std::filesystem::exists(sourceModelPath)) {
            LOG("[ModelImporter Error] Source model does not exist: '{}'", sourceModelPath);
            return false;
        }

        ModelImportOptions options;
        options.flipUVs = flipUVs;

        Assimp::Importer importer;
        const aiScene* scene = ReadScene(importer, sourceModelPath, options);
        if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode) {
            LOG("[ModelImporter Error] Assimp failed importing '{}': {}", sourceModelPath, importer.GetErrorString());
            return false;
        }

        std::error_code ec;
        std::filesystem::create_directories(outputDir, ec);

        const std::filesystem::path srcPath(sourceModelPath);
        const std::filesystem::path outBaseDir(outputDir);
        const std::string safeModel = SanitizeFileComponent(srcPath.stem().string());

        ExportedGeometry geo;
        geo.meshRemap.assign(scene->mNumMeshes, -1);
        std::vector<unsigned int> exportedMaterial;

        // 1. Mallas -> .cmesh
        for (unsigned int i = 0; i < scene->mNumMeshes; ++i) {
            std::vector<Vertex> vertices;
            std::vector<unsigned int> indices;
            std::string meshName;
            if (!MeshImporter::ExtractFromAssimp(scene->mMeshes[i], i, vertices, indices, meshName) || indices.empty()) {
                continue;
            }
            const std::string meshFileName = std::format("{}_{}_{}.cmesh", safeModel, i, SanitizeFileComponent(meshName));
            const std::filesystem::path meshFullPath = outBaseDir / meshFileName;
            if (!MeshImporter::Save(vertices, indices, meshName, meshFullPath.string())) {
                return false;
            }
            geo.meshRemap[i] = static_cast<int32_t>(geo.meshFiles.size());
            geo.meshFiles.push_back(meshFileName);
            geo.meshFullPaths.push_back(meshFullPath.string());
            exportedMaterial.push_back(scene->mMeshes[i]->mMaterialIndex);
        }

        // 2. Texturas de los materiales -> .ctex (una por fichero de textura distinto)
        std::unordered_map<unsigned int, int32_t> materialToTexture;
        std::unordered_map<std::string, int32_t> fileToTexture;
        for (unsigned int m = 0; m < scene->mNumMaterials; ++m) {
            const std::filesystem::path texFile = FindMaterialTexture(scene->mMaterials[m], srcPath.parent_path());
            if (texFile.empty()) continue;
            const std::string key = texFile.generic_string();
            auto found = fileToTexture.find(key);
            if (found == fileToTexture.end()) {
                const std::string ctexName = SanitizeFileComponent(texFile.stem().string()) + ".ctex";
                const std::filesystem::path ctexFullPath = outBaseDir / ctexName;
                if (!TextureImporter::ExportFromFile(texFile.string(), ctexFullPath.string())) continue;
                found = fileToTexture.emplace(key, static_cast<int32_t>(geo.textureFiles.size())).first;
                geo.textureFiles.push_back(ctexName);
                geo.textureFullPaths.push_back(ctexFullPath.string());
            }
            materialToTexture[m] = found->second;
        }
        for (unsigned int mat : exportedMaterial) {
            auto it = materialToTexture.find(mat);
            geo.meshTextureIndices.push_back(it != materialToTexture.end() ? it->second : -1);
        }

        // 3. Jerarquia + manifiesto .cmodel
        LoadedModel tempModel;
        tempModel.name = srcPath.stem().string();
        BuildModelHierarchy(scene, options, geo.meshRemap, tempModel);

        const std::filesystem::path cmodelPath = outBaseDir / (safeModel + ".cmodel");
        if (!Save(tempModel, geo.meshFiles, geo.textureFiles, geo.meshTextureIndices, cmodelPath.string())) {
            return false;
        }

        if (outInfo) {
            outInfo->modelFilePath = cmodelPath.string();
            outInfo->meshFilePaths = geo.meshFullPaths;
            outInfo->textureFilePaths = geo.textureFullPaths;
            outInfo->textureFilePath = geo.textureFullPaths.empty() ? std::string() : geo.textureFullPaths.front();
        }
        return true;
    }

    bool ModelImporter::ExportWithMeta(AssetMeta& meta,
                                       const std::string& libraryRoot,
                                       const TextureLibraryResolver& resolveTexture) {
        if (!std::filesystem::exists(meta.assetPath)) {
            LOG("[ModelImporter Error] Asset file missing: '{}'", meta.assetPath);
            return false;
        }

        Assimp::Importer importer;
        const aiScene* scene = ReadScene(importer, meta.assetPath, meta.modelOptions);
        if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode) {
            LOG("[ModelImporter Error] Assimp failed importing '{}': {}", meta.assetPath, importer.GetErrorString());
            return false;
        }

        const std::filesystem::path libBase(libraryRoot);
        const std::filesystem::path modelsDir = libBase / "Models";
        const std::filesystem::path meshesDir = libBase / "Meshes";
        const std::filesystem::path texturesDir = libBase / "Textures";
        std::error_code ec;
        std::filesystem::create_directories(modelsDir, ec);
        std::filesystem::create_directories(meshesDir, ec);
        std::filesystem::create_directories(texturesDir, ec);

        const std::filesystem::path srcPath(meta.assetPath);

        ExportedGeometry geo;
        geo.meshRemap.assign(scene->mNumMeshes, -1);
        std::vector<unsigned int> exportedMaterial;
        std::vector<SubMeshMeta> updatedSubMeshes;
        updatedSubMeshes.reserve(scene->mNumMeshes);

        // 1. Mallas -> Library/Meshes/<UUID>.cmesh (UUID persistente guardado en el .meta)
        for (unsigned int i = 0; i < scene->mNumMeshes; ++i) {
            std::vector<Vertex> vertices;
            std::vector<unsigned int> indices;
            std::string meshName;
            if (!MeshImporter::ExtractFromAssimp(scene->mMeshes[i], i, vertices, indices, meshName) || indices.empty()) {
                continue;
            }

            const size_t exportIndex = updatedSubMeshes.size();
            const UID subUID = (exportIndex < meta.subMeshes.size() && meta.subMeshes[exportIndex].uid != INVALID_UID)
                ? meta.subMeshes[exportIndex].uid
                : UUID::Generate();

            const std::string meshFileName = UUID::ToHexString(subUID) + ".cmesh";
            const std::filesystem::path meshFullPath = (meshesDir / meshFileName).lexically_normal();
            if (!MeshImporter::Save(vertices, indices, meshName, meshFullPath.string())) {
                return false;
            }

            SubMeshMeta sm;
            sm.uid = subUID;
            sm.name = meshName;
            sm.libraryFile = meshFullPath.generic_string();
            updatedSubMeshes.push_back(std::move(sm));

            geo.meshRemap[i] = static_cast<int32_t>(geo.meshFiles.size());
            geo.meshFiles.push_back("../Meshes/" + meshFileName);
            exportedMaterial.push_back(scene->mMeshes[i]->mMaterialIndex);
        }
        meta.subMeshes = std::move(updatedSubMeshes);

        // 2. Textura difusa de cada material -> .ctex compilado de /Assets (o uno propio en Library/Textures)
        std::unordered_map<unsigned int, int32_t> materialToTexture;
        if (meta.modelOptions.importTextures) {
            std::unordered_map<std::string, int32_t> ctexToIndex;
            for (unsigned int m = 0; m < scene->mNumMaterials; ++m) {
                const std::filesystem::path texFile = FindMaterialTexture(scene->mMaterials[m], srcPath.parent_path());
                if (texFile.empty()) continue;

                std::string ctexPath = resolveTexture ? resolveTexture(texFile.generic_string()) : std::string();
                if (ctexPath.empty() || !std::filesystem::exists(ctexPath)) {
                    const std::string ctexName = UUID::ToHexString(UUID::FromString(texFile.generic_string())) + ".ctex";
                    const std::filesystem::path ctexFullPath = (texturesDir / ctexName).lexically_normal();
                    if (!std::filesystem::exists(ctexFullPath) &&
                        !TextureImporter::ExportFromFile(texFile.string(), ctexFullPath.string())) {
                        LOG("[ModelImporter Warning] Could not compile texture '{}' for '{}'", texFile.string(), meta.assetPath);
                        continue;
                    }
                    ctexPath = ctexFullPath.generic_string();
                }

                const std::string key = std::filesystem::path(ctexPath).lexically_normal().generic_string();
                auto found = ctexToIndex.find(key);
                if (found == ctexToIndex.end()) {
                    std::filesystem::path rel = std::filesystem::relative(key, modelsDir, ec);
                    geo.textureFiles.push_back(!ec && !rel.empty() ? rel.generic_string() : key);
                    found = ctexToIndex.emplace(key, static_cast<int32_t>(geo.textureFiles.size() - 1)).first;
                }
                materialToTexture[m] = found->second;
            }
        }
        for (unsigned int mat : exportedMaterial) {
            auto it = materialToTexture.find(mat);
            geo.meshTextureIndices.push_back(it != materialToTexture.end() ? it->second : -1);
        }

        // 3. Jerarquia (con ejes/escala/camaras/luces segun el .meta) + manifiesto .cmodel
        LoadedModel tempModel;
        tempModel.name = srcPath.stem().string();
        BuildModelHierarchy(scene, meta.modelOptions, geo.meshRemap, tempModel);

        const std::filesystem::path cmodelPath = (modelsDir / (UUID::ToHexString(meta.uid) + ".cmodel")).lexically_normal();
        if (!Save(tempModel, geo.meshFiles, geo.textureFiles, geo.meshTextureIndices, cmodelPath.string())) {
            return false;
        }

        meta.libraryFile = cmodelPath.generic_string();
        meta.sourceTimestamp = AssetMetaSerializer::GetFileTimestamp(meta.assetPath);
        LOG("[ModelImporter] Compiled '{}': {} meshes, {} textures, {} cameras, {} lights in file",
            meta.assetPath, geo.meshFiles.size(), geo.textureFiles.size(), scene->mNumCameras, scene->mNumLights);
        return true;
    }

    bool ModelImporter::Save(const LoadedModel& model,
                             const std::vector<std::string>& meshFileNames,
                             const std::vector<std::string>& textureFileNames,
                             const std::vector<int32_t>& meshTextureIndices,
                             const std::string& outputCmodelPath) {
        const std::filesystem::path outPath(outputCmodelPath);
        if (outPath.has_parent_path()) {
            std::error_code ec;
            std::filesystem::create_directories(outPath.parent_path(), ec);
        }

        std::ofstream file(outputCmodelPath, std::ios::binary | std::ios::trunc);
        if (!file.is_open()) {
            LOG("[ModelImporter Error] Cannot open output file for writing: '{}'", outputCmodelPath);
            return false;
        }

        ModelBinaryHeader header;
        header.modelNameLength = static_cast<uint32_t>(model.name.size());
        header.textureField = static_cast<uint32_t>(textureFileNames.size());
        header.numMeshes = static_cast<uint32_t>(meshFileNames.size());

        file.write(reinterpret_cast<const char*>(&header), sizeof(header));
        if (header.modelNameLength > 0) {
            file.write(model.name.data(), header.modelNameLength);
        }
        for (const auto& texFile : textureFileNames) {
            WriteString(file, texFile);
        }
        for (const auto& meshFile : meshFileNames) {
            WriteString(file, meshFile);
        }
        for (size_t i = 0; i < meshFileNames.size(); ++i) {
            const int32_t texIndex = (i < meshTextureIndices.size()) ? meshTextureIndices[i] : -1;
            WritePod(file, texIndex);
        }
        WriteModelNode(file, model.rootNode);

        if (!file.good()) {
            LOG("[ModelImporter Error] Write failure while saving '{}'", outputCmodelPath);
            return false;
        }

        LOG("[ModelImporter] Exported custom binary model '{}' ({} meshes, {} textures) -> '{}'",
            model.name, meshFileNames.size(), textureFileNames.size(), outputCmodelPath);
        return true;
    }

    // ======================================================================
    // Carga (sin Assimp ni DevIL)
    // ======================================================================
    namespace {
        std::filesystem::path ResolveRelative(const std::filesystem::path& modelFile, const std::string& rel) {
            std::filesystem::path p(rel);
            if (p.is_relative()) {
                p = (modelFile.parent_path() / p).lexically_normal();
            }
            return p;
        }

        std::shared_ptr<ResourceMesh> AcquireMeshResource(const std::filesystem::path& meshPath) {
            if (!App || !App->resources) return nullptr;
            std::shared_ptr<ResourceMesh> resMesh;
            const UID existingUID = App->resources->FindUIDByLibraryPath(meshPath.string());
            if (existingUID != INVALID_UID) {
                resMesh = App->resources->GetMeshResource(existingUID);
                if (resMesh && !resMesh->IsLoadedInMemory()) {
                    resMesh->LoadInMemory();
                }
            }
            if (!resMesh) {
                resMesh = App->resources->GetOrLoadMesh(meshPath.string());
            }
            return resMesh;
        }

        std::shared_ptr<ResourceTexture> AcquireTextureResource(const std::filesystem::path& texPath) {
            if (!App || !App->resources || !std::filesystem::exists(texPath)) return nullptr;
            std::shared_ptr<ResourceTexture> resTex;
            const UID existingUID = App->resources->FindUIDByLibraryPath(texPath.string());
            if (existingUID != INVALID_UID) {
                resTex = App->resources->GetTextureResource(existingUID);
                if (resTex && !resTex->IsLoadedInMemory()) {
                    resTex->LoadInMemory();
                }
            }
            if (!resTex) {
                resTex = App->resources->GetOrLoadTexture(texPath.string());
            }
            return resTex;
        }

        struct InstantiateContext {
            const LoadedModel* model = nullptr;
            const std::vector<std::shared_ptr<ResourceMesh>>* meshResources = nullptr;
            const std::vector<std::shared_ptr<ResourceTexture>>* textureResources = nullptr;
        };

        void AttachMesh(GameObject* go, unsigned int meshIndex, const InstantiateContext& ctx) {
            const auto& meshes = ctx.model->meshes;
            if (meshIndex >= meshes.size() || !meshes[meshIndex]) return;

            const auto& resMesh = (*ctx.meshResources)[meshIndex];
            if (resMesh) go->AddComponent<ComponentMesh>(resMesh);
            else         go->AddComponent<ComponentMesh>(meshes[meshIndex]);

            const int32_t texIndex = (meshIndex < ctx.model->meshTextureIndices.size())
                ? ctx.model->meshTextureIndices[meshIndex] : -1;
            if (texIndex >= 0 && static_cast<size_t>(texIndex) < ctx.textureResources->size() &&
                (*ctx.textureResources)[texIndex]) {
                go->AddComponent<ComponentTexture>((*ctx.textureResources)[texIndex]);
            } else if (texIndex >= 0 && static_cast<size_t>(texIndex) < ctx.model->textures.size() &&
                       ctx.model->textures[texIndex]) {
                go->AddComponent<ComponentTexture>(ctx.model->textures[texIndex]);
            } else {
                go->AddComponent<ComponentTexture>(); // Malla sin material: sin textura
            }
        }

        void InstantiateNode(const ModelNode& node, GameObject* go, const InstantiateContext& ctx) {
            if (auto* t = go->GetTransform()) {
                t->SetLocalMatrix(node.transform);
            }

            if (node.meshIndices.size() == 1) {
                AttachMesh(go, node.meshIndices.front(), ctx);
            } else {
                // Varias mallas en un nodo (multi-material): un hijo por malla
                for (unsigned int meshIndex : node.meshIndices) {
                    const auto& meshes = ctx.model->meshes;
                    std::string childName = (meshIndex < meshes.size() && meshes[meshIndex] && !meshes[meshIndex]->GetName().empty())
                        ? meshes[meshIndex]->GetName() : std::format("Mesh_{}", meshIndex);
                    AttachMesh(go->CreateChild(childName), meshIndex, ctx);
                }
            }

            if (node.type == ModelNodeType::Camera) {
                if (auto* cam = go->AddComponent<CameraComponent>()) {
                    cam->SetNearPlane(node.cameraNear);
                    cam->SetFarPlane(node.cameraFar);
                    cam->SetFOV(node.cameraFovDegrees);
                }
            }

            for (const auto& child : node.children) {
                InstantiateNode(child, go->CreateChild(child.name.empty() ? "Node" : child.name), ctx);
            }
        }
    } // namespace

    std::shared_ptr<LoadedModel> ModelImporter::Load(const std::string& cmodelPath, bool instantiateInScene) {
        const auto startTime = std::chrono::high_resolution_clock::now();

        std::ifstream file(cmodelPath, std::ios::binary);
        if (!file.is_open()) {
            LOG("[ModelImporter Error] Cannot open model file: '{}'", cmodelPath);
            return nullptr;
        }

        ModelBinaryHeader header;
        file.read(reinterpret_cast<char*>(&header), sizeof(header));
        if (!file || header.magic != MAGIC) {
            LOG("[ModelImporter Error] Invalid magic header in '{}'", cmodelPath);
            return nullptr;
        }
        if (header.version < 1 || header.version > VERSION) {
            LOG("[ModelImporter Error] Unsupported model version {} in '{}'", header.version, cmodelPath);
            return nullptr;
        }
        const bool isV1 = (header.version == 1);
        if (header.modelNameLength > MAX_STRING || header.numMeshes > MAX_ITEMS ||
            (isV1 ? header.textureField > MAX_STRING : header.textureField > MAX_ITEMS)) {
            LOG("[ModelImporter Error] Corrupted header fields in '{}'", cmodelPath);
            return nullptr;
        }

        auto model = std::make_shared<LoadedModel>();
        const std::filesystem::path modelFsPath(cmodelPath);
        model->filePath = cmodelPath;
        model->directory = modelFsPath.parent_path().string();

        if (header.modelNameLength > 0) {
            model->name.resize(header.modelNameLength);
            file.read(model->name.data(), header.modelNameLength);
            if (!file) return nullptr;
        } else {
            model->name = modelFsPath.stem().string();
        }

        // Texturas: v1 = una ruta sin prefijo de longitud; v2 = lista de cadenas
        std::vector<std::string> texRelPaths;
        if (isV1) {
            if (header.textureField > 0) {
                std::string tex(header.textureField, '\0');
                file.read(tex.data(), header.textureField);
                if (!file) return nullptr;
                texRelPaths.push_back(std::move(tex));
            }
        } else {
            texRelPaths.resize(header.textureField);
            for (auto& tex : texRelPaths) {
                if (!ReadString(file, tex)) return nullptr;
            }
        }

        std::vector<std::string> meshRelPaths(header.numMeshes);
        for (auto& meshRel : meshRelPaths) {
            if (!ReadString(file, meshRel)) {
                LOG("[ModelImporter Error] Unexpected EOF reading mesh entry in '{}'", cmodelPath);
                return nullptr;
            }
        }

        model->meshTextureIndices.assign(header.numMeshes, texRelPaths.empty() ? -1 : 0);
        if (!isV1) {
            for (auto& texIndex : model->meshTextureIndices) {
                if (!ReadPod(file, texIndex)) return nullptr;
            }
        }

        if (!ReadModelNode(file, model->rootNode, header.version)) {
            LOG("[ModelImporter Error] Failed reading node hierarchy in '{}'", cmodelPath);
            return nullptr;
        }

        // Mallas (.cmesh): el vector queda alineado con los indices aunque alguna falle
        model->meshes.resize(meshRelPaths.size());
        std::vector<std::shared_ptr<ResourceMesh>> resMeshes(meshRelPaths.size());
        for (size_t i = 0; i < meshRelPaths.size(); ++i) {
            const std::filesystem::path meshPath = ResolveRelative(modelFsPath, meshRelPaths[i]);
            resMeshes[i] = AcquireMeshResource(meshPath);
            model->meshes[i] = resMeshes[i] ? resMeshes[i]->GetMesh() : MeshImporter::Load(meshPath.string());
            if (const auto& mesh = model->meshes[i]) {
                model->totalVertices += mesh->GetVertexCount();
                model->totalIndices  += mesh->GetIndexCount();
                model->totalFaces    += mesh->GetFaceCount();
            } else {
                LOG("[ModelImporter Warning] Missing mesh '{}' referenced by '{}'", meshPath.string(), cmodelPath);
            }
        }

        // Texturas (.ctex): una sola vez en memoria aunque las usen varias mallas
        model->textures.resize(texRelPaths.size());
        std::vector<std::shared_ptr<ResourceTexture>> resTextures(texRelPaths.size());
        for (size_t i = 0; i < texRelPaths.size(); ++i) {
            const std::filesystem::path texPath = ResolveRelative(modelFsPath, texRelPaths[i]);
            resTextures[i] = AcquireTextureResource(texPath);
            if (resTextures[i]) {
                model->textures[i] = resTextures[i]->GetTexture();
            } else if (std::filesystem::exists(texPath)) {
                model->textures[i] = TextureImporter::Load(texPath.string());
            }
        }
        if (!model->textures.empty()) {
            model->diffuseTexture = model->textures.front();
        }

        if (instantiateInScene && App && App->GetRootGameObject()) {
            InstantiateContext ctx;
            ctx.model = model.get();
            ctx.meshResources = &resMeshes;
            ctx.textureResources = &resTextures;

            GameObject* modelGO = App->GetRootGameObject()->CreateChild(model->name);
            model->modelGameObject = modelGO;
            InstantiateNode(model->rootNode, modelGO, ctx);

            if (App->render && model->diffuseTexture) {
                App->render->textureMode = ModuleRender::TextureMode::DiffuseTexture;
                App->render->textureEnabled = true;
            }
            if (!App->GetSelectedGameObject()) {
                App->SetSelectedGameObject(modelGO);
            }
            if (App->scene) {
                App->scene->RebuildOctree();
            }
        }

        const auto endTime = std::chrono::high_resolution_clock::now();
        const double elapsedMs = std::chrono::duration<double, std::milli>(endTime - startTime).count();
        LOG("[ModelImporter] Loaded custom binary model '{}' in {:.2f} ms (No Assimp/DevIL! Meshes: {}, Textures: {}, Verts: {})",
            model->name, elapsedMs, model->meshes.size(), model->textures.size(), model->totalVertices);

        // Una vez instanciado, los dueños de mallas y texturas son los componentes (via
        // ModuleResources y su contador de referencias). Si el LoadedModel guardara aqui
        // otro shared_ptr, la memoria no se liberaria al borrar los GameObjects.
        if (instantiateInScene) {
            model->meshes.clear();
            model->textures.clear();
            model->diffuseTexture.reset();
        }
        return model;
    }

    bool ModelImporter::IsValid(const std::string& filePath) {
        std::ifstream file(filePath, std::ios::binary);
        if (!file.is_open()) return false;

        ModelBinaryHeader header;
        file.read(reinterpret_cast<char*>(&header), sizeof(header));
        return file && header.magic == MAGIC && header.version >= 1 && header.version <= VERSION;
    }

    uint32_t ModelImporter::GetFileVersion(const std::string& filePath) {
        std::ifstream file(filePath, std::ios::binary);
        if (!file.is_open()) return 0;

        ModelBinaryHeader header;
        file.read(reinterpret_cast<char*>(&header), sizeof(header));
        return (file && header.magic == MAGIC) ? header.version : 0;
    }

} // namespace Castor
