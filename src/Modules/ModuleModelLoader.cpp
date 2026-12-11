#include "ModuleModelLoader.h"
#include "Core/Application.h"
#include "Modules/ModuleRender.h"
#include "Modules/ModuleScene.h"
#include "Modules/ModuleResources.h"
#include "Renderer/TextureLoader.h"
#include "Scene/GameObject.h"
#include "Scene/ComponentTransform.h"
#include "Scene/ComponentMesh.h"
#include "Scene/ComponentTexture.h"
#include "Resources/MeshImporter.h"
#include "Resources/ModelImporter.h"
#include <algorithm>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <assimp/version.h>
#include <chrono>
#include <filesystem>
#include <format>

ModuleModelLoader::ModuleModelLoader() = default;

ModuleModelLoader::~ModuleModelLoader() {
    CleanUp();
}

bool ModuleModelLoader::Init() {
    LOG("================ INITIALIZING 3D & IMAGE LIBRARIES ================");

    // 1. Assimp Initialization & Version Logging
    assimpVersion = std::format("{}.{}.{}", aiGetVersionMajor(), aiGetVersionMinor(), aiGetVersionRevision());
    LOG("[Assimp] Open Asset Import Library initialized successfully (Version: {})", assimpVersion);

    // 2. DevIL Initialization via TextureLoader
    if (TextureLoader::Init()) {
        devilVersion = TextureLoader::GetDevILVersion();
    } else {
        devilVersion = "Error";
    }

    LOG("====================================================================");

    // Auto-load BakerHouse if available at startup
    const std::string defaultPath = "Assets/BakerHouse.fbx";
    if (std::filesystem::exists(defaultPath)) {
        LOG("[ModelLoader] Auto-loading startup model: '{}'", defaultPath);
        LoadModel(defaultPath);
    }

    return true;
}

bool ModuleModelLoader::LoadModel(const std::string& filePath) {
    auto startTime = std::chrono::high_resolution_clock::now();

    if (!std::filesystem::exists(filePath)) {
        LOG("[ModelLoader Error] File does not exist: '{}'", filePath);
        return false;
    }

    std::string ext = std::filesystem::path(filePath).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

    // Custom Binary Model (.cmodel) - zero Assimp/DevIL dependency at runtime
    if (ext == ".cmodel") {
        auto model = Castor::ModelImporter::Load(filePath, true);
        if (!model) return false;
        currentModel = model;
        loadedModels.push_back(model);
        return true;
    }

    // Custom Binary Mesh (.cmesh) - zero Assimp dependency at runtime
    if (ext == ".cmesh") {
        std::shared_ptr<Castor::ResourceMesh> resMesh = (App && App->resources)
            ? App->resources->GetOrLoadMesh(filePath)
            : nullptr;
        std::shared_ptr<Mesh> mesh = resMesh ? resMesh->GetMesh() : Castor::MeshImporter::Load(filePath);
        if (!mesh) return false;

        auto model = std::make_shared<LoadedModel>();
        std::filesystem::path p(filePath);
        model->name = mesh->GetName().empty() ? p.stem().string() : mesh->GetName();
        model->filePath = filePath;
        model->directory = p.parent_path().string();
        model->meshes.push_back(mesh);
        model->totalVertices = mesh->GetVertexCount();
        model->totalIndices = mesh->GetIndexCount();
        model->totalFaces = mesh->GetFaceCount();

        if (App && App->GetRootGameObject()) {
            GameObject* meshGO = App->GetRootGameObject()->CreateChild(model->name);
            if (resMesh) {
                meshGO->AddComponent<ComponentMesh>(resMesh);
            } else {
                meshGO->AddComponent<ComponentMesh>(mesh);
            }
            meshGO->AddComponent<ComponentTexture>();
            model->modelGameObject = meshGO;
            App->SetSelectedGameObject(meshGO);
            if (App->scene) {
                App->scene->RebuildOctree();
            }
        }

        currentModel = model;
        loadedModels.push_back(model);
        return true;
    }

    // Prefer precompiled custom binary .cmodel from /Library (eliminates FBX/Assimp in runtime)
    if (App && App->resources) {
        if (const Castor::AssetMeta* meta = App->resources->FindAssetMeta(filePath)) {
            if (meta->type == Castor::ResourceType::Model &&
                !meta->libraryFile.empty() &&
                std::filesystem::exists(meta->libraryFile)) {
                LOG("[ModelLoader] Loading '{}' via compiled /Library binary '{}' (No Assimp)...",
                    filePath, meta->libraryFile);
                auto model = Castor::ModelImporter::Load(meta->libraryFile, true);
                if (model) {
                    model->filePath = filePath;
                    currentModel = model;
                    loadedModels.push_back(model);
                    return true;
                }
            }
        }
    }

    LOG("----------------------------------------------------------------");
    LOG("[Assimp] Importing 3D Model: '{}'...", filePath);

    Assimp::Importer importer;

    // Standard optimization and post-processing flags for real-time 3D rendering
    unsigned int flags = aiProcess_Triangulate |
                         aiProcess_GenSmoothNormals |
                         aiProcess_JoinIdenticalVertices |
                         aiProcess_SortByPType |
                         aiProcess_ImproveCacheLocality;
    if (flipUVs) {
        flags |= aiProcess_FlipUVs;
    }

    const aiScene* scene = importer.ReadFile(filePath, flags);

    if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode) {
        LOG("[Assimp Error] Failed to load model '{}': {}", filePath, importer.GetErrorString());
        return false;
    }

    auto model = std::make_shared<LoadedModel>();
    std::filesystem::path p(filePath);
    model->name = p.stem().string();
    model->filePath = filePath;
    model->directory = p.parent_path().string();

    LOG("[Assimp] File structure: {} meshes, {} materials, {} textures, {} animations",
        scene->mNumMeshes, scene->mNumMaterials, scene->mNumTextures, scene->mNumAnimations);

    // 1. Process all meshes in the scene (deduplicated via ModuleResources when available)
    model->meshes.resize(scene->mNumMeshes);
    std::vector<std::shared_ptr<Castor::ResourceMesh>> meshResources(scene->mNumMeshes);
    for (unsigned int i = 0; i < scene->mNumMeshes; ++i) {
        std::string meshKey = std::format("{}#Mesh_{}", filePath, i);
        if (App && App->resources) {
            Castor::UID existingUID = App->resources->FindUIDByPath(meshKey);
            if (existingUID != Castor::INVALID_UID) {
                auto existingRes = App->resources->GetMeshResource(existingUID);
                if (existingRes) {
                    if (!existingRes->IsLoadedInMemory()) {
                        existingRes->SetMesh(ProcessMesh(scene->mMeshes[i], scene, i));
                    }
                    meshResources[i] = existingRes;
                    model->meshes[i] = existingRes->GetMesh();
                }
            }
        }

        if (!model->meshes[i]) {
            model->meshes[i] = ProcessMesh(scene->mMeshes[i], scene, i);
            if (model->meshes[i] && App && App->resources) {
                meshResources[i] = App->resources->GetOrRegisterMesh(meshKey, model->meshes[i]);
            }
        }

        if (model->meshes[i]) {
            model->totalVertices += model->meshes[i]->GetVertexCount();
            model->totalIndices  += model->meshes[i]->GetIndexCount();
            model->totalFaces    += model->meshes[i]->GetFaceCount();
        }
    }

    // 2. Recursively process node hierarchy starting from root for metadata inspection
    LOG("[Assimp] Traversing scene node hierarchy...");
    ProcessNode(scene->mRootNode, scene, model->rootNode, *model, 0);

    // 3. Auto-detect and load diffuse texture for model via ResourceManager (deduplicated)
    std::shared_ptr<Castor::ResourceTexture> modelTextureRes = nullptr;
    std::shared_ptr<Texture> modelTexture = nullptr;

    for (unsigned int m = 0; m < scene->mNumMaterials; ++m) {
        aiString texPath;
        if (scene->mMaterials[m]->GetTexture(aiTextureType_DIFFUSE, 0, &texPath) == AI_SUCCESS) {
            std::filesystem::path tp(texPath.C_Str());
            std::filesystem::path fullPath = std::filesystem::path(model->directory) / tp;
            if (!std::filesystem::exists(fullPath)) {
                fullPath = std::filesystem::path(model->directory) / tp.filename();
            }
            if (std::filesystem::exists(fullPath)) {
                if (App && App->resources) {
                    modelTextureRes = App->resources->GetOrLoadTexture(fullPath.string());
                    if (modelTextureRes) {
                        modelTexture = modelTextureRes->GetTexture();
                    }
                } else {
                    modelTexture = TextureLoader::LoadTexture(fullPath.string());
                }
                if (modelTexture) {
                    LOG("[Assimp] Loaded diffuse texture from material: '{}'", fullPath.string());
                    break;
                }
            }
        }
    }

    model->diffuseTexture = modelTexture;

    if (App && App->render) {
        if (modelTexture) {
            App->render->activeTexture = modelTexture;
            App->render->textureMode = ModuleRender::TextureMode::DiffuseTexture;
            App->render->textureEnabled = true;
        }
    }

    // Instantiate GameObject hierarchy in the Scene: one GameObject per imported mesh
    if (App && App->GetRootGameObject()) {
        GameObject* sceneRoot = App->GetRootGameObject();
        GameObject* modelGO = sceneRoot->CreateChild(model->name);
        model->modelGameObject = modelGO;

        for (size_t i = 0; i < model->meshes.size(); ++i) {
            const auto& mesh = model->meshes[i];
            if (!mesh) continue;

            std::string meshName = mesh->GetName().empty() ? std::format("Mesh_{}", i) : mesh->GetName();
            GameObject* meshGO = modelGO->CreateChild(meshName);

            // 3 componentes requeridos: Transform (creado por GameObject), Mesh, Texture
            if (meshResources[i]) {
                meshGO->AddComponent<ComponentMesh>(meshResources[i]);
            } else {
                meshGO->AddComponent<ComponentMesh>(mesh);
            }

            if (modelTextureRes) {
                meshGO->AddComponent<ComponentTexture>(modelTextureRes);
            } else {
                meshGO->AddComponent<ComponentTexture>(model->diffuseTexture);
            }
        }

        if (!App->GetSelectedGameObject()) {
            App->SetSelectedGameObject(modelGO);
        }
        if (App->scene) {
            App->scene->RebuildOctree();
        }
        LOG("[Scene] Instantiated GameObject hierarchy for '{}' ({} mesh GameObjects) under Scene root",
            model->name, model->meshes.size());
    }

    auto endTime = std::chrono::high_resolution_clock::now();
    double elapsedMs = std::chrono::duration<double, std::milli>(endTime - startTime).count();

    currentModel = model;
    loadedModels.push_back(model);

    LOG("[Assimp] Model '{}' loaded successfully in {:.2f} ms!", model->name, elapsedMs);
    LOG("  -> Meshes:   {}", model->meshes.size());
    LOG("  -> Vertices: {}", model->totalVertices);
    LOG("  -> Faces:    {}", model->totalFaces);
    LOG("  -> Indices:  {}", model->totalIndices);
    LOG("----------------------------------------------------------------");

    return true;
}

GameObject* ModuleModelLoader::BuildGameObjectHierarchy(const aiNode* node, const aiScene* scene, GameObject* parentGO,
                                                     const std::vector<std::shared_ptr<Mesh>>& meshes,
                                                     std::shared_ptr<Texture> texture) {
    if (!node || !parentGO) return nullptr;

    std::string nodeName = (node->mName.length > 0) ? node->mName.C_Str() : "Node";
    GameObject* go = parentGO->CreateChild(nodeName);

    // Convert Assimp matrix to GLM and set local matrix on ComponentTransform
    const aiMatrix4x4& t = node->mTransformation;
    glm::mat4 localMat(
        t.a1, t.b1, t.c1, t.d1,
        t.a2, t.b2, t.c2, t.d2,
        t.a3, t.b3, t.c3, t.d3,
        t.a4, t.b4, t.c4, t.d4
    );
    go->GetTransform()->SetLocalMatrix(localMat);

    // Attach 3 components: Transform (created by GameObject), Mesh, Texture
    if (node->mNumMeshes == 1) {
        unsigned int meshIdx = node->mMeshes[0];
        if (meshIdx < meshes.size()) {
            go->AddComponent<ComponentMesh>(meshes[meshIdx]);
        } else {
            go->AddComponent<ComponentMesh>();
        }
        go->AddComponent<ComponentTexture>(texture);
    } else if (node->mNumMeshes > 1) {
        unsigned int mesh0Idx = node->mMeshes[0];
        if (mesh0Idx < meshes.size()) {
            go->AddComponent<ComponentMesh>(meshes[mesh0Idx]);
        } else {
            go->AddComponent<ComponentMesh>();
        }
        go->AddComponent<ComponentTexture>(texture);

        for (unsigned int m = 1; m < node->mNumMeshes; ++m) {
            unsigned int meshIdx = node->mMeshes[m];
            std::string subName = (meshIdx < meshes.size() && meshes[meshIdx]) ?
                                  meshes[meshIdx]->GetName() : (nodeName + "_SubMesh" + std::to_string(m));
            GameObject* subGO = go->CreateChild(subName);
            if (meshIdx < meshes.size()) {
                subGO->AddComponent<ComponentMesh>(meshes[meshIdx]);
            } else {
                subGO->AddComponent<ComponentMesh>();
            }
            subGO->AddComponent<ComponentTexture>(texture);
        }
    } else {
        go->AddComponent<ComponentMesh>();
        go->AddComponent<ComponentTexture>(texture);
    }

    // Recursively process child nodes
    for (unsigned int c = 0; c < node->mNumChildren; ++c) {
        BuildGameObjectHierarchy(node->mChildren[c], scene, go, meshes, texture);
    }

    return go;
}

void ModuleModelLoader::ProcessNode(const aiNode* node, const aiScene* scene, ModelNode& outNode, LoadedModel& model, int depth) {
    if (!node) return;

    outNode.name = node->mName.C_Str();

    // Convert Assimp row-major matrix to GLM column-major matrix
    const aiMatrix4x4& t = node->mTransformation;
    outNode.transform = glm::mat4(
        t.a1, t.b1, t.c1, t.d1,
        t.a2, t.b2, t.c2, t.d2,
        t.a3, t.b3, t.c3, t.d3,
        t.a4, t.b4, t.c4, t.d4
    );

    std::string indent(depth * 2, ' ');
    LOG("{}  + Node: '{}' (Meshes: {}, Children: {})", indent, outNode.name, node->mNumMeshes, node->mNumChildren);

    // Store mesh indices associated with this node
    outNode.meshIndices.reserve(node->mNumMeshes);
    for (unsigned int i = 0; i < node->mNumMeshes; ++i) {
        outNode.meshIndices.push_back(node->mMeshes[i]);
    }

    // Recursively process child nodes
    outNode.children.resize(node->mNumChildren);
    for (unsigned int i = 0; i < node->mNumChildren; ++i) {
        ProcessNode(node->mChildren[i], scene, outNode.children[i], model, depth + 1);
    }
}

std::shared_ptr<Mesh> ModuleModelLoader::ProcessMesh(const aiMesh* mesh, const aiScene* scene, size_t meshIndex) {
    (void)scene;
    auto createdMesh = Castor::MeshImporter::ImportFromAssimp(mesh, meshIndex);
    if (!createdMesh) return nullptr;

    LOG("    [Mesh #{}] '{}': {} vertices, {} faces, {} indices (Normals: {}, UVs: {})",
        meshIndex,
        createdMesh->GetName(),
        mesh->mNumVertices,
        mesh->mNumFaces,
        createdMesh->GetIndexCount(),
        mesh->HasNormals() ? "Yes" : "No",
        mesh->HasTextureCoords(0) ? "Yes" : "No");

    return createdMesh;
}

void ModuleModelLoader::ClearModels() {
    if (App && App->GetRootGameObject()) {
        for (auto& model : loadedModels) {
            if (model && model->modelGameObject) {
                App->GetRootGameObject()->DeleteChild(model->modelGameObject);
            }
        }
    }
    currentModel = nullptr;
    loadedModels.clear();
}

bool ModuleModelLoader::CleanUp() {
    if (isCleanedUp) return true;
    isCleanedUp = true;
    LOG("Shutting down Model Loader & DevIL...");
    ClearModels();
    TextureLoader::CleanUp();
    return true;
}

void ModuleModelLoader::SetFlipUVs(bool flip) {
    if (flipUVs == flip) return;
    flipUVs = flip;

    LOG("[Assimp] Toggling UV V-axis flip: {}", flipUVs ? "Enabled (V inverted)" : "Disabled (Standard OpenGL)");

    for (auto& model : loadedModels) {
        if (!model) continue;
        for (auto& mesh : model->meshes) {
            if (!mesh) continue;
            auto vertices = mesh->GetVertices();
            auto indices = mesh->GetIndices();
            for (auto& v : vertices) {
                v.texCoords.y = 1.0f - v.texCoords.y;
            }
            mesh->Setup(vertices, indices);
        }
    }

    if (App && App->GetRootGameObject()) {
        std::function<void(GameObject*)> refresh = [&](GameObject* go) {
            if (!go) return;
            if (auto* mc = go->GetComponent<ComponentMesh>()) {
                if (mc->GetMesh()) {
                    auto meshShared = mc->GetMeshShared();
                    bool vNorm = mc->showVertexNormals;
                    bool fNorm = mc->showFaceNormals;
                    float nLen = mc->normalLineLength;
                    mc->SetMesh(meshShared);
                    mc->showVertexNormals = vNorm;
                    mc->showFaceNormals = fNorm;
                    mc->normalLineLength = nLen;
                }
            }
            for (const auto& child : go->GetChildren()) {
                refresh(child.get());
            }
        };
        refresh(App->GetRootGameObject());
    }
}
