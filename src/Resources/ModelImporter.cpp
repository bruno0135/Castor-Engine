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
#include "Scene/ComponentMesh.h"
#include "Scene/ComponentTexture.h"

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <format>
#include <fstream>

namespace Castor {

    namespace {
        #pragma pack(push, 1)
        struct ModelBinaryHeader {
            uint32_t magic = ModelImporter::MAGIC;
            uint32_t version = ModelImporter::VERSION;
            uint32_t modelNameLength = 0;
            uint32_t texturePathLength = 0;
            uint32_t numMeshes = 0;
        };
        #pragma pack(pop)

        static_assert(sizeof(ModelBinaryHeader) == 20, "ModelBinaryHeader must remain 20 bytes");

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
            uint32_t len = static_cast<uint32_t>(str.size());
            file.write(reinterpret_cast<const char*>(&len), sizeof(len));
            if (len > 0) {
                file.write(str.data(), len);
            }
        }

        bool ReadString(std::ifstream& file, std::string& outStr, uint32_t maxLen = 4096) {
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

        void WriteModelNode(std::ofstream& file, const ModelNode& node) {
            WriteString(file, node.name);
            const float* matPtr = glm::value_ptr(node.transform);
            file.write(reinterpret_cast<const char*>(matPtr), 16 * sizeof(float));

            uint32_t numMeshIdx = static_cast<uint32_t>(node.meshIndices.size());
            file.write(reinterpret_cast<const char*>(&numMeshIdx), sizeof(numMeshIdx));
            if (numMeshIdx > 0) {
                file.write(reinterpret_cast<const char*>(node.meshIndices.data()),
                           static_cast<std::streamsize>(numMeshIdx * sizeof(uint32_t)));
            }

            uint32_t numChildren = static_cast<uint32_t>(node.children.size());
            file.write(reinterpret_cast<const char*>(&numChildren), sizeof(numChildren));
            for (const auto& child : node.children) {
                WriteModelNode(file, child);
            }
        }

        bool ReadModelNode(std::ifstream& file, ModelNode& outNode) {
            if (!ReadString(file, outNode.name)) return false;

            float matData[16] = {};
            file.read(reinterpret_cast<char*>(matData), sizeof(matData));
            if (!file) return false;
            outNode.transform = glm::make_mat4(matData);

            uint32_t numMeshIdx = 0;
            file.read(reinterpret_cast<char*>(&numMeshIdx), sizeof(numMeshIdx));
            if (!file || numMeshIdx > 65536) return false;
            outNode.meshIndices.resize(numMeshIdx);
            if (numMeshIdx > 0) {
                file.read(reinterpret_cast<char*>(outNode.meshIndices.data()),
                          static_cast<std::streamsize>(numMeshIdx * sizeof(uint32_t)));
                if (!file) return false;
            }

            uint32_t numChildren = 0;
            file.read(reinterpret_cast<char*>(&numChildren), sizeof(numChildren));
            if (!file || numChildren > 65536) return false;
            outNode.children.resize(numChildren);
            for (uint32_t i = 0; i < numChildren; ++i) {
                if (!ReadModelNode(file, outNode.children[i])) return false;
            }
            return true;
        }

        void ConvertAiNode(const aiNode* node, ModelNode& outNode) {
            if (!node) return;
            outNode.name = node->mName.C_Str();
            const aiMatrix4x4& t = node->mTransformation;
            outNode.transform = glm::mat4(
                t.a1, t.b1, t.c1, t.d1,
                t.a2, t.b2, t.c2, t.d2,
                t.a3, t.b3, t.c3, t.d3,
                t.a4, t.b4, t.c4, t.d4
            );
            outNode.meshIndices.reserve(node->mNumMeshes);
            for (unsigned int i = 0; i < node->mNumMeshes; ++i) {
                outNode.meshIndices.push_back(node->mMeshes[i]);
            }
            outNode.children.resize(node->mNumChildren);
            for (unsigned int i = 0; i < node->mNumChildren; ++i) {
                ConvertAiNode(node->mChildren[i], outNode.children[i]);
            }
        }
    } // namespace

    bool ModelImporter::ExportFromAssimp(const std::string& sourceModelPath,
                                         const std::string& outputDir,
                                         bool flipUVs,
                                         ModelExportInfo* outInfo) {
        if (!std::filesystem::exists(sourceModelPath)) {
            LOG("[ModelImporter Error] Source model does not exist: '{}'", sourceModelPath);
            return false;
        }

        Assimp::Importer importer;
        unsigned int flags = aiProcess_Triangulate |
                             aiProcess_GenSmoothNormals |
                             aiProcess_JoinIdenticalVertices |
                             aiProcess_SortByPType |
                             aiProcess_ImproveCacheLocality;
        if (flipUVs) {
            flags |= aiProcess_FlipUVs;
        }

        const aiScene* scene = importer.ReadFile(sourceModelPath, flags);
        if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode) {
            LOG("[ModelImporter Error] Assimp failed importing '{}': {}", sourceModelPath, importer.GetErrorString());
            return false;
        }

        std::error_code ec;
        std::filesystem::create_directories(outputDir, ec);

        std::filesystem::path srcPath(sourceModelPath);
        std::filesystem::path outBaseDir(outputDir);
        std::string modelName = srcPath.stem().string();
        std::string safeModel = SanitizeFileComponent(modelName);

        LoadedModel tempModel;
        tempModel.name = modelName;
        ConvertAiNode(scene->mRootNode, tempModel.rootNode);

        // 1. Export each mesh to .cmesh (CPU-only, no OpenGL dependency)
        std::vector<std::string> meshRelPaths;
        meshRelPaths.reserve(scene->mNumMeshes);
        for (unsigned int i = 0; i < scene->mNumMeshes; ++i) {
            std::vector<Vertex> vertices;
            std::vector<unsigned int> indices;
            std::string meshName;
            if (!MeshImporter::ExtractFromAssimp(scene->mMeshes[i], i, vertices, indices, meshName)) {
                continue;
            }

            std::string safeMesh = SanitizeFileComponent(meshName);
            std::string meshFileName = std::format("{}_{}_{}.cmesh", safeModel, i, safeMesh);
            std::filesystem::path meshFullPath = outBaseDir / meshFileName;

            if (!MeshImporter::Save(vertices, indices, meshName, meshFullPath.string())) {
                return false;
            }
            meshRelPaths.push_back(meshFileName);
            if (outInfo) {
                outInfo->meshFilePaths.push_back(meshFullPath.string());
            }
        }

        // 2. Export diffuse texture (if present in material) to .ctex
        std::string textureFileName;
        std::filesystem::path srcDir = srcPath.parent_path();
        for (unsigned int m = 0; m < scene->mNumMaterials; ++m) {
            aiString texPath;
            if (scene->mMaterials[m]->GetTexture(aiTextureType_DIFFUSE, 0, &texPath) == AI_SUCCESS) {
                std::filesystem::path tp(texPath.C_Str());
                std::filesystem::path fullTexPath = srcDir / tp;
                if (!std::filesystem::exists(fullTexPath)) {
                    fullTexPath = srcDir / tp.filename();
                }
                if (std::filesystem::exists(fullTexPath)) {
                    textureFileName = SanitizeFileComponent(tp.stem().string()) + ".ctex";
                    std::filesystem::path ctexFullPath = outBaseDir / textureFileName;
                    if (TextureImporter::ExportFromFile(fullTexPath.string(), ctexFullPath.string())) {
                        if (outInfo) {
                            outInfo->textureFilePath = ctexFullPath.string();
                        }
                    } else {
                        textureFileName.clear();
                    }
                    break;
                }
            }
        }

        // 3. Save .cmodel manifest
        std::filesystem::path cmodelPath = outBaseDir / (safeModel + ".cmodel");
        if (!Save(tempModel, meshRelPaths, textureFileName, cmodelPath.string())) {
            return false;
        }
        if (outInfo) {
            outInfo->modelFilePath = cmodelPath.string();
        }
        return true;
    }

    bool ModelImporter::ExportWithMeta(AssetMeta& meta,
                                         const std::string& libraryRoot,
                                         const std::string& resolvedDiffuseCtex) {
        if (!std::filesystem::exists(meta.assetPath)) {
            LOG("[ModelImporter Error] Asset file missing: '{}'", meta.assetPath);
            return false;
        }

        Assimp::Importer importer;
        unsigned int flags = aiProcess_Triangulate | aiProcess_SortByPType | aiProcess_ImproveCacheLocality;
        if (meta.modelOptions.genSmoothNormals)      flags |= aiProcess_GenSmoothNormals;
        if (meta.modelOptions.joinIdenticalVertices) flags |= aiProcess_JoinIdenticalVertices;
        if (meta.modelOptions.flipUVs)               flags |= aiProcess_FlipUVs;

        const aiScene* scene = importer.ReadFile(meta.assetPath, flags);
        if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode) {
            LOG("[ModelImporter Error] Assimp failed importing '{}': {}", meta.assetPath, importer.GetErrorString());
            return false;
        }

        std::filesystem::path libBase(libraryRoot);
        std::filesystem::path modelsDir = libBase / "Models";
        std::filesystem::path meshesDir = libBase / "Meshes";
        std::filesystem::path texturesDir = libBase / "Textures";
        std::error_code ec;
        std::filesystem::create_directories(modelsDir, ec);
        std::filesystem::create_directories(meshesDir, ec);
        std::filesystem::create_directories(texturesDir, ec);

        std::filesystem::path srcPath(meta.assetPath);
        LoadedModel tempModel;
        tempModel.name = srcPath.stem().string();
        ConvertAiNode(scene->mRootNode, tempModel.rootNode);

        std::vector<SubMeshMeta> updatedSubMeshes;
        std::vector<std::string> meshRelPaths;
        updatedSubMeshes.reserve(scene->mNumMeshes);
        meshRelPaths.reserve(scene->mNumMeshes);

        for (unsigned int i = 0; i < scene->mNumMeshes; ++i) {
            std::vector<Vertex> vertices;
            std::vector<unsigned int> indices;
            std::string meshName;
            if (!MeshImporter::ExtractFromAssimp(scene->mMeshes[i], i, vertices, indices, meshName)) {
                continue;
            }

            if (std::abs(meta.modelOptions.importScale - 1.0f) > 1e-5f) {
                for (auto& v : vertices) {
                    v.position *= meta.modelOptions.importScale;
                }
            }

            UID subUID = (i < meta.subMeshes.size() && meta.subMeshes[i].uid != INVALID_UID)
                ? meta.subMeshes[i].uid
                : UUID::Generate();

            std::string meshFileName = UUID::ToHexString(subUID) + ".cmesh";
            std::filesystem::path meshFullPath = (meshesDir / meshFileName).lexically_normal();

            if (!MeshImporter::Save(vertices, indices, meshName, meshFullPath.string())) {
                return false;
            }

            SubMeshMeta sm;
            sm.uid = subUID;
            sm.name = meshName;
            sm.libraryFile = meshFullPath.generic_string();
            updatedSubMeshes.push_back(std::move(sm));
            meshRelPaths.push_back("../Meshes/" + meshFileName);
        }

        meta.subMeshes = std::move(updatedSubMeshes);

        // Resolve diffuse texture reference for .cmodel
        std::string texRelPath;
        if (meta.modelOptions.importTextures) {
            if (!resolvedDiffuseCtex.empty() && std::filesystem::exists(resolvedDiffuseCtex)) {
                std::filesystem::path rel = std::filesystem::relative(resolvedDiffuseCtex, modelsDir, ec);
                texRelPath = !ec ? rel.generic_string() : resolvedDiffuseCtex;
            } else {
                std::filesystem::path srcDir = srcPath.parent_path();
                for (unsigned int m = 0; m < scene->mNumMaterials; ++m) {
                    aiString texPath;
                    if (scene->mMaterials[m]->GetTexture(aiTextureType_DIFFUSE, 0, &texPath) == AI_SUCCESS) {
                        std::filesystem::path tp(texPath.C_Str());
                        std::filesystem::path fullTexPath = srcDir / tp;
                        if (!std::filesystem::exists(fullTexPath)) {
                            fullTexPath = srcDir / tp.filename();
                        }
                        if (std::filesystem::exists(fullTexPath)) {
                            std::string ctexName = UUID::ToHexString(UUID::FromString(fullTexPath.generic_string())) + ".ctex";
                            std::filesystem::path ctexFullPath = (texturesDir / ctexName).lexically_normal();
                            if (std::filesystem::exists(ctexFullPath) ||
                                TextureImporter::ExportFromFile(fullTexPath.string(), ctexFullPath.string())) {
                                texRelPath = "../Textures/" + ctexName;
                            }
                            break;
                        }
                    }
                }
            }
        }

        std::filesystem::path cmodelPath = (modelsDir / (UUID::ToHexString(meta.uid) + ".cmodel")).lexically_normal();
        if (!Save(tempModel, meshRelPaths, texRelPath, cmodelPath.string())) {
            return false;
        }

        meta.libraryFile = cmodelPath.generic_string();
        meta.sourceTimestamp = AssetMetaSerializer::GetFileTimestamp(meta.assetPath);
        return true;
    }

    bool ModelImporter::Save(const LoadedModel& model,
                             const std::vector<std::string>& meshFileNames,
                             const std::string& textureFileName,
                             const std::string& outputCmodelPath) {
        std::filesystem::path outPath(outputCmodelPath);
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
        header.magic = MAGIC;
        header.version = VERSION;
        header.modelNameLength = static_cast<uint32_t>(model.name.size());
        header.texturePathLength = static_cast<uint32_t>(textureFileName.size());
        header.numMeshes = static_cast<uint32_t>(meshFileNames.size());

        file.write(reinterpret_cast<const char*>(&header), sizeof(header));
        if (header.modelNameLength > 0) {
            file.write(model.name.data(), header.modelNameLength);
        }
        if (header.texturePathLength > 0) {
            file.write(textureFileName.data(), header.texturePathLength);
        }

        for (const auto& meshFile : meshFileNames) {
            WriteString(file, meshFile);
        }

        WriteModelNode(file, model.rootNode);

        if (!file.good()) {
            LOG("[ModelImporter Error] Write failure while saving '{}'", outputCmodelPath);
            return false;
        }

        LOG("[ModelImporter] Exported custom binary model '{}' ({} meshes) -> '{}'",
            model.name, meshFileNames.size(), outputCmodelPath);
        return true;
    }

    std::shared_ptr<LoadedModel> ModelImporter::Load(const std::string& cmodelPath, bool instantiateInScene) {
        auto startTime = std::chrono::high_resolution_clock::now();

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
        if (header.version != VERSION) {
            LOG("[ModelImporter Error] Unsupported model version {} in '{}'", header.version, cmodelPath);
            return nullptr;
        }
        if (header.modelNameLength > 4096 || header.texturePathLength > 4096 || header.numMeshes > 65536) {
            LOG("[ModelImporter Error] Corrupted header fields in '{}'", cmodelPath);
            return nullptr;
        }

        auto model = std::make_shared<LoadedModel>();
        std::filesystem::path modelFsPath(cmodelPath);
        model->filePath = cmodelPath;
        model->directory = modelFsPath.parent_path().string();

        if (header.modelNameLength > 0) {
            model->name.resize(header.modelNameLength);
            file.read(model->name.data(), header.modelNameLength);
            if (!file) return nullptr;
        } else {
            model->name = modelFsPath.stem().string();
        }

        std::string texRelPath;
        if (header.texturePathLength > 0) {
            texRelPath.resize(header.texturePathLength);
            file.read(texRelPath.data(), header.texturePathLength);
            if (!file) return nullptr;
        }

        std::vector<std::string> meshRelPaths(header.numMeshes);
        for (uint32_t i = 0; i < header.numMeshes; ++i) {
            if (!ReadString(file, meshRelPaths[i])) {
                LOG("[ModelImporter Error] Unexpected EOF reading mesh entry in '{}'", cmodelPath);
                return nullptr;
            }
        }

        if (!ReadModelNode(file, model->rootNode)) {
            LOG("[ModelImporter Error] Failed reading node hierarchy in '{}'", cmodelPath);
            return nullptr;
        }

        // Load referenced .cmesh binaries (zero Assimp)
        model->meshes.reserve(meshRelPaths.size());
        std::vector<std::shared_ptr<ResourceMesh>> resMeshes;
        resMeshes.reserve(meshRelPaths.size());
        for (const auto& meshRel : meshRelPaths) {
            std::filesystem::path meshPath(meshRel);
            if (meshPath.is_relative()) {
                meshPath = (modelFsPath.parent_path() / meshPath).lexically_normal();
            }
            std::shared_ptr<ResourceMesh> resMesh = nullptr;
            if (App && App->resources) {
                UID existingUID = App->resources->FindUIDByLibraryPath(meshPath.string());
                if (existingUID != INVALID_UID) {
                    resMesh = App->resources->GetMeshResource(existingUID);
                    if (resMesh && !resMesh->IsLoadedInMemory()) {
                        resMesh->LoadInMemory();
                    }
                }
                if (!resMesh) {
                    resMesh = App->resources->GetOrLoadMesh(meshPath.string());
                }
            }
            auto loadedMesh = resMesh ? resMesh->GetMesh() : MeshImporter::Load(meshPath.string());
            if (loadedMesh) {
                model->totalVertices += loadedMesh->GetVertexCount();
                model->totalIndices  += loadedMesh->GetIndexCount();
                model->totalFaces    += loadedMesh->GetFaceCount();
                model->meshes.push_back(loadedMesh);
                resMeshes.push_back(resMesh);
            }
        }

        // Load referenced .ctex binary (zero DevIL)
        std::shared_ptr<ResourceTexture> resTex = nullptr;
        if (!texRelPath.empty()) {
            std::filesystem::path texPath(texRelPath);
            if (texPath.is_relative()) {
                texPath = (modelFsPath.parent_path() / texPath).lexically_normal();
            }
            if (std::filesystem::exists(texPath)) {
                if (App && App->resources) {
                    UID existingTexUID = App->resources->FindUIDByLibraryPath(texPath.string());
                    if (existingTexUID != INVALID_UID) {
                        resTex = App->resources->GetTextureResource(existingTexUID);
                        if (resTex && !resTex->IsLoadedInMemory()) {
                            resTex->LoadInMemory();
                        }
                    }
                    if (!resTex) {
                        resTex = App->resources->GetOrLoadTexture(texPath.string());
                    }
                    if (resTex) model->diffuseTexture = resTex->GetTexture();
                } else {
                    model->diffuseTexture = TextureImporter::Load(texPath.string());
                }
            }
        }

        if (instantiateInScene && App && App->GetRootGameObject()) {
            GameObject* sceneRoot = App->GetRootGameObject();
            GameObject* modelGO = sceneRoot->CreateChild(model->name);
            model->modelGameObject = modelGO;

            for (size_t i = 0; i < model->meshes.size(); ++i) {
                const auto& mesh = model->meshes[i];
                if (!mesh) continue;
                std::string meshName = mesh->GetName().empty() ? std::format("Mesh_{}", i) : mesh->GetName();
                GameObject* meshGO = modelGO->CreateChild(meshName);
                if (i < resMeshes.size() && resMeshes[i]) {
                    meshGO->AddComponent<ComponentMesh>(resMeshes[i]);
                } else {
                    meshGO->AddComponent<ComponentMesh>(mesh);
                }
                if (resTex) {
                    meshGO->AddComponent<ComponentTexture>(resTex);
                } else {
                    meshGO->AddComponent<ComponentTexture>(model->diffuseTexture);
                }
            }

            if (App->render && model->diffuseTexture) {
                App->render->activeTexture = model->diffuseTexture;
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

        auto endTime = std::chrono::high_resolution_clock::now();
        double elapsedMs = std::chrono::duration<double, std::milli>(endTime - startTime).count();

        LOG("[ModelImporter] Loaded custom binary model '{}' in {:.2f} ms (No Assimp/DevIL! Meshes: {}, Verts: {})",
            model->name, elapsedMs, model->meshes.size(), model->totalVertices);
        return model;
    }

    bool ModelImporter::IsValid(const std::string& filePath) {
        std::ifstream file(filePath, std::ios::binary);
        if (!file.is_open()) return false;

        ModelBinaryHeader header;
        file.read(reinterpret_cast<char*>(&header), sizeof(header));
        return file && header.magic == MAGIC && header.version == VERSION;
    }

} // namespace Castor
