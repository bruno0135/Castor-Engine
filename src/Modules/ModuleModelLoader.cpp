#include "ModuleModelLoader.h"
#include "Core/Application.h"
#include "Modules/ModuleScene.h"
#include "Modules/ModuleResources.h"
#include "Renderer/TextureLoader.h"
#include "Scene/GameObject.h"
#include "Scene/ComponentMesh.h"
#include "Scene/ComponentTexture.h"
#include "Resources/ModelImporter.h"
#include <algorithm>
#include <assimp/version.h>
#include <chrono>
#include <filesystem>

ModuleModelLoader::ModuleModelLoader() = default;

ModuleModelLoader::~ModuleModelLoader() {
    CleanUp();
}

bool ModuleModelLoader::Init() {
    assimpVersion = std::format("{}.{}.{}", aiGetVersionMajor(), aiGetVersionMinor(), aiGetVersionRevision());
    LOG("[Assimp] Open Asset Import Library initialized (Version: {})", assimpVersion);

    devilVersion = TextureLoader::Init() ? TextureLoader::GetDevILVersion() : "Error";

    // La escena inicial la carga ModuleScene::Init
    return true;
}

GameObject* ModuleModelLoader::LoadModel(const std::string& filePath) {
    const auto startTime = std::chrono::high_resolution_clock::now();

    if (!std::filesystem::exists(filePath)) {
        LOG("[ModelLoader Error] File does not exist: '{}'", filePath);
        return nullptr;
    }
    if (!App->resources || !App->GetRootGameObject()) {
        LOG("[ModelLoader Error] Resource manager or scene not available, cannot load '{}'", filePath);
        return nullptr;
    }

    std::string ext = std::filesystem::path(filePath).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

    // Modelo binario propio (.cmodel): sin Assimp ni DevIL
    if (ext == ".cmodel") {
        auto model = Castor::ModelImporter::Load(filePath, true);
        return model ? model->modelGameObject : nullptr;
    }

    // Malla binaria propia (.cmesh): un GameObject con esa malla
    if (ext == ".cmesh") {
        std::shared_ptr<Castor::ResourceMesh> resMesh = App->resources->GetOrLoadMesh(filePath);
        if (!resMesh) return nullptr;

        const std::string name = resMesh->GetName().empty()
            ? std::filesystem::path(filePath).stem().string() : resMesh->GetName();
        GameObject* meshGO = App->GetRootGameObject()->CreateChild(name);
        meshGO->AddComponent<ComponentMesh>(resMesh);
        meshGO->AddComponent<ComponentTexture>();
        App->SetSelectedGameObject(meshGO);
        App->scene->RebuildOctree();
        return meshGO;
    }

    // Modelos de /Assets (FBX, OBJ...): se compilan una vez a /Library (.cmodel + .cmesh + .ctex)
    // y siempre se instancian desde ese binario. Assimp solo se usa al importar, nunca al cargar.
    if (!App->resources->ImportAsset(filePath, false)) {
        LOG("[ModelLoader Error] Could not import '{}' into /Library", filePath);
        return nullptr;
    }

    const Castor::AssetMeta* meta = App->resources->FindAssetMeta(filePath);
    if (!meta || meta->type != Castor::ResourceType::Model ||
        meta->libraryFile.empty() || !std::filesystem::exists(meta->libraryFile)) {
        LOG("[ModelLoader Error] '{}' has no compiled model in /Library", filePath);
        return nullptr;
    }

    auto model = Castor::ModelImporter::Load(meta->libraryFile, true);
    if (!model) return nullptr;

    const auto endTime = std::chrono::high_resolution_clock::now();
    const double elapsedMs = std::chrono::duration<double, std::milli>(endTime - startTime).count();
    LOG("[ModelLoader] Model '{}' ready in {:.2f} ms ({} vertices)", model->name, elapsedMs, model->totalVertices);
    return model->modelGameObject;
}

bool ModuleModelLoader::CleanUp() {
    if (isCleanedUp) return true;
    isCleanedUp = true;
    TextureLoader::CleanUp();
    return true;
}
