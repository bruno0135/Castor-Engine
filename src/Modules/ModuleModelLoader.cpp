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
#include <assimp/version.h>
#include <chrono>
#include <filesystem>
#include <format>
#include <functional>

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

    // La escena inicial (StreetEnvironment) la carga ModuleScene::Init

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

    // Modelos de /Assets (FBX, OBJ...): se compilan una vez a /Library (.cmodel + .cmesh + .ctex)
    // y siempre se instancian desde ese binario. Assimp solo se usa al importar, nunca al cargar.
    if (!App || !App->resources) {
        LOG("[ModelLoader Error] Resource manager not available, cannot import '{}'", filePath);
        return false;
    }

    if (!App->resources->ImportAsset(filePath, false)) {
        LOG("[ModelLoader Error] Could not import '{}' into /Library", filePath);
        return false;
    }

    const Castor::AssetMeta* meta = App->resources->FindAssetMeta(filePath);
    if (!meta || meta->type != Castor::ResourceType::Model ||
        meta->libraryFile.empty() || !std::filesystem::exists(meta->libraryFile)) {
        LOG("[ModelLoader Error] '{}' has no compiled model in /Library", filePath);
        return false;
    }

    LOG("[ModelLoader] Loading '{}' via compiled /Library binary '{}' (No Assimp)...", filePath, meta->libraryFile);
    auto model = Castor::ModelImporter::Load(meta->libraryFile, true);
    if (!model) return false;

    const auto endTime = std::chrono::high_resolution_clock::now();
    const double elapsedMs = std::chrono::duration<double, std::milli>(endTime - startTime).count();

    model->filePath = filePath;
    currentModel = model;
    loadedModels.push_back(model);

    LOG("[ModelLoader] Model '{}' ready in {:.2f} ms ({} meshes, {} textures, {} vertices)",
        model->name, elapsedMs, model->meshes.size(), model->textures.size(), model->totalVertices);
    return true;
}

void ModuleModelLoader::ForgetSceneObjects() {
    for (auto& model : loadedModels) {
        if (model) {
            model->modelGameObject = nullptr;
        }
    }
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
