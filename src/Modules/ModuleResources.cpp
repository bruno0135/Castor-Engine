#include "Modules/ModuleResources.h"
#include "Core/Application.h"
#include "Scene/GameObject.h"
#include "Scene/ComponentMesh.h"
#include "Scene/ComponentTexture.h"
#include "Resources/MeshImporter.h"
#include "Resources/TextureImporter.h"
#include "Resources/ModelImporter.h"
#include "Renderer/PrimitiveLibrary.h"
#include "Core/Globals.h"
#include <algorithm>
#include <filesystem>
#include <functional>

ModuleResources::ModuleResources() = default;

ModuleResources::~ModuleResources() {
    CleanUp();
}

bool ModuleResources::Init() {
    LOG("Initializing Resource Manager (UUID + Reference Counting + .meta / Library)...");
    isCleanedUp = false;
    SyncAssets();
    return true;
}

bool ModuleResources::CleanUp() {
    if (isCleanedUp) return true;
    isCleanedUp = true;

    LOG("Shutting down Resource Manager ({} registered resources)...", resources.size());
    for (auto& [uid, res] : resources) {
        if (res) {
            res->UnloadFromMemory();
        }
    }
    resources.clear();
    pathToUID.clear();
    libraryToUID.clear();
    assetMetas.clear();
    return true;
}

void ModuleResources::SetRootDirectories(const std::string& assetsDir, const std::string& libraryDir) {
    assetsRoot = assetsDir;
    libraryRoot = libraryDir;
}

std::string ModuleResources::NormalizePath(const std::string& path) {
    if (path.empty()) return {};

    // Preserve virtual/procedural keys such as "Primitive::CubeIndexed"
    if (path.find("::") != std::string::npos) {
        return path;
    }

    std::filesystem::path p(path);
    std::string norm = p.lexically_normal().generic_string();
    while (norm.size() >= 2 && norm[0] == '.' && norm[1] == '/') {
        norm.erase(0, 2);
    }
    std::transform(norm.begin(), norm.end(), norm.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return norm;
}

Castor::UID ModuleResources::FindUIDByPath(const std::string& path) const {
    std::string key = NormalizePath(path);
    auto it = pathToUID.find(key);
    return (it != pathToUID.end()) ? it->second : Castor::INVALID_UID;
}

Castor::UID ModuleResources::FindUIDByLibraryPath(const std::string& libraryPath) const {
    std::string key = NormalizePath(libraryPath);
    auto it = libraryToUID.find(key);
    return (it != libraryToUID.end()) ? it->second : Castor::INVALID_UID;
}

std::shared_ptr<Castor::Resource> ModuleResources::GetResource(Castor::UID uid) const {
    if (uid == Castor::INVALID_UID) return nullptr;
    auto it = resources.find(uid);
    return (it != resources.end()) ? it->second : nullptr;
}

std::shared_ptr<Castor::ResourceMesh> ModuleResources::GetMeshResource(Castor::UID uid) const {
    auto res = GetResource(uid);
    if (res && res->GetType() == Castor::ResourceType::Mesh) {
        return std::static_pointer_cast<Castor::ResourceMesh>(res);
    }
    return nullptr;
}

std::shared_ptr<Castor::ResourceTexture> ModuleResources::GetTextureResource(Castor::UID uid) const {
    auto res = GetResource(uid);
    if (res && res->GetType() == Castor::ResourceType::Texture) {
        return std::static_pointer_cast<Castor::ResourceTexture>(res);
    }
    return nullptr;
}

const Castor::AssetMeta* ModuleResources::FindAssetMeta(const std::string& assetPath) const {
    std::string key = NormalizePath(assetPath);
    auto it = assetMetas.find(key);
    return (it != assetMetas.end()) ? &it->second : nullptr;
}

Castor::AssetMeta* ModuleResources::FindAssetMetaMutable(const std::string& assetPath) {
    std::string key = NormalizePath(assetPath);
    auto it = assetMetas.find(key);
    return (it != assetMetas.end()) ? &it->second : nullptr;
}

bool ModuleResources::NeedsCompilation(const Castor::AssetMeta& meta, const std::string& assetPath) const {
    if (!meta.IsValid()) return true;
    if (meta.libraryFile.empty() || !std::filesystem::exists(meta.libraryFile)) {
        return true;
    }

    int64_t currentTimestamp = Castor::AssetMetaSerializer::GetFileTimestamp(assetPath);
    if (currentTimestamp != meta.sourceTimestamp) {
        return true;
    }

    if (meta.type == Castor::ResourceType::Model) {
        // .cmodel de una version anterior del formato: recompilar
        if (Castor::ModelImporter::GetFileVersion(meta.libraryFile) != Castor::ModelImporter::VERSION) return true;
        if (meta.subMeshes.empty()) return true;
        for (const auto& sm : meta.subMeshes) {
            if (sm.uid == Castor::INVALID_UID || sm.libraryFile.empty() || !std::filesystem::exists(sm.libraryFile)) {
                return true;
            }
        }
    }

    return false;
}

bool ModuleResources::CompileAsset(Castor::AssetMeta& meta) {
    std::filesystem::path libBase(libraryRoot);
    std::error_code ec;
    std::filesystem::create_directories(libBase / "Textures", ec);
    std::filesystem::create_directories(libBase / "Meshes", ec);
    std::filesystem::create_directories(libBase / "Models", ec);

    std::string hexUID = Castor::UUID::ToHexString(meta.uid);

    if (meta.type == Castor::ResourceType::Texture) {
        std::filesystem::path outCtex = (libBase / "Textures" / (hexUID + ".ctex")).lexically_normal();
        if (!Castor::TextureImporter::ExportFromFile(meta.assetPath, outCtex.string(), meta.textureOptions)) {
            return false;
        }
        meta.libraryFile = outCtex.generic_string();
        meta.sourceTimestamp = Castor::AssetMetaSerializer::GetFileTimestamp(meta.assetPath);
        return true;
    }

    if (meta.type == Castor::ResourceType::Mesh) {
        std::filesystem::path outCmesh = (libBase / "Meshes" / (hexUID + ".cmesh")).lexically_normal();
        std::filesystem::copy_file(meta.assetPath, outCmesh, std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) {
            LOG("[ModuleResources Error] Failed copying .cmesh '{}' to '{}': {}",
                meta.assetPath, outCmesh.string(), ec.message());
            return false;
        }
        meta.libraryFile = outCmesh.generic_string();
        meta.sourceTimestamp = Castor::AssetMetaSerializer::GetFileTimestamp(meta.assetPath);
        return true;
    }

    if (meta.type == Castor::ResourceType::Model) {
        // Cada material del modelo reutiliza el .ctex de su textura en /Assets (importandola si hace falta),
        // asi una textura compartida por varios modelos solo existe una vez en /Library y en memoria
        auto resolveTexture = [this](const std::string& textureAssetPath) -> std::string {
            const Castor::AssetMeta* texMeta = FindAssetMeta(textureAssetPath);
            if (!texMeta && ImportAsset(textureAssetPath, false)) {
                texMeta = FindAssetMeta(textureAssetPath);
            }
            return (texMeta && texMeta->type == Castor::ResourceType::Texture) ? texMeta->libraryFile : std::string();
        };
        return Castor::ModelImporter::ExportWithMeta(meta, libraryRoot, resolveTexture);
    }

    return false;
}

void ModuleResources::RegisterMetaResources(const Castor::AssetMeta& meta) {
    if (!meta.IsValid()) return;

    if (meta.type == Castor::ResourceType::Texture) {
        auto existing = GetTextureResource(meta.uid);
        if (!existing) {
            existing = std::make_shared<Castor::ResourceTexture>(meta.uid);
            resources[meta.uid] = existing;
        }
        existing->SetAssetsFile(meta.assetPath);
        existing->SetLibraryFile(meta.libraryFile);
        existing->SetName(std::filesystem::path(meta.assetPath).filename().string());

        pathToUID[NormalizePath(meta.assetPath)] = meta.uid;
        if (!meta.libraryFile.empty()) {
            libraryToUID[NormalizePath(meta.libraryFile)] = meta.uid;
        }
    } else if (meta.type == Castor::ResourceType::Mesh) {
        auto existing = GetMeshResource(meta.uid);
        if (!existing) {
            existing = std::make_shared<Castor::ResourceMesh>(meta.uid);
            resources[meta.uid] = existing;
        }
        existing->SetAssetsFile(meta.assetPath);
        existing->SetLibraryFile(meta.libraryFile);
        existing->SetName(std::filesystem::path(meta.assetPath).stem().string());

        pathToUID[NormalizePath(meta.assetPath)] = meta.uid;
        if (!meta.libraryFile.empty()) {
            libraryToUID[NormalizePath(meta.libraryFile)] = meta.uid;
        }
    } else if (meta.type == Castor::ResourceType::Model) {
        if (!meta.libraryFile.empty()) {
            libraryToUID[NormalizePath(meta.libraryFile)] = meta.uid;
        }
        for (size_t i = 0; i < meta.subMeshes.size(); ++i) {
            const auto& sm = meta.subMeshes[i];
            if (sm.uid == Castor::INVALID_UID) continue;

            auto existing = GetMeshResource(sm.uid);
            if (!existing) {
                existing = std::make_shared<Castor::ResourceMesh>(sm.uid);
                resources[sm.uid] = existing;
            }
            std::string subKey = std::format("{}#Mesh_{}", meta.assetPath, i);
            existing->SetAssetsFile(meta.assetPath);
            existing->SetLibraryFile(sm.libraryFile);
            existing->SetName(sm.name.empty() ? std::format("Mesh_{}", i) : sm.name);

            pathToUID[NormalizePath(subKey)] = sm.uid;
            if (!sm.libraryFile.empty()) {
                libraryToUID[NormalizePath(sm.libraryFile)] = sm.uid;
            }
        }
    }
}

bool ModuleResources::ImportAsset(const std::string& assetPath, bool forceRecompile) {
    if (!std::filesystem::exists(assetPath) || std::filesystem::is_directory(assetPath)) {
        return false;
    }

    Castor::ResourceType detectedType = Castor::AssetMetaSerializer::DetectAssetType(assetPath);
    if (detectedType == Castor::ResourceType::Unknown) {
        return false;
    }

    std::string normAsset = std::filesystem::path(assetPath).lexically_normal().generic_string();
    std::string metaPath = Castor::AssetMetaSerializer::GetMetaPath(normAsset);

    Castor::AssetMeta meta;
    bool metaExisted = std::filesystem::exists(metaPath);
    if (metaExisted) {
        if (!Castor::AssetMetaSerializer::Load(metaPath, meta)) {
            metaExisted = false;
        }
    }

    if (!metaExisted) {
        meta = Castor::AssetMeta{};
        meta.uid = Castor::UUID::Generate();
        meta.type = detectedType;
        meta.assetPath = normAsset;
        meta.sourceTimestamp = 0;
        forceRecompile = true;
    } else {
        meta.assetPath = normAsset;
        if (meta.type == Castor::ResourceType::Unknown) {
            meta.type = detectedType;
        }
    }

    bool needsCompile = forceRecompile || NeedsCompilation(meta, normAsset);
    if (needsCompile) {
        if (!CompileAsset(meta)) {
            LOG("[ModuleResources Error] Compilation failed for asset '{}'", normAsset);
            return false;
        }
        Castor::AssetMetaSerializer::Save(meta, metaPath);
    }

    assetMetas[NormalizePath(normAsset)] = meta;
    RegisterMetaResources(meta);
    return true;
}

bool ModuleResources::ReimportAsset(const std::string& assetPath) {
    if (!ImportAsset(assetPath, true)) {
        return false;
    }

    // If any associated resource is currently loaded in GPU memory, reload it cleanly
    if (const auto* meta = FindAssetMeta(assetPath)) {
        if (meta->type == Castor::ResourceType::Texture) {
            if (auto texRes = GetTextureResource(meta->uid)) {
                if (texRes->IsLoadedInMemory() || texRes->GetReferenceCount() > 0) {
                    texRes->UnloadFromMemory();
                    texRes->LoadInMemory();
                }
            }
        } else if (meta->type == Castor::ResourceType::Model) {
            for (const auto& sm : meta->subMeshes) {
                if (auto meshRes = GetMeshResource(sm.uid)) {
                    if (meshRes->IsLoadedInMemory() || meshRes->GetReferenceCount() > 0) {
                        meshRes->UnloadFromMemory();
                        meshRes->LoadInMemory();
                    }
                }
            }
        }
    }
    return true;
}

bool ModuleResources::UpdateAssetMeta(const Castor::AssetMeta& updatedMeta, bool reimport) {
    if (!updatedMeta.IsValid() || updatedMeta.assetPath.empty()) return false;

    std::string metaPath = Castor::AssetMetaSerializer::GetMetaPath(updatedMeta.assetPath);
    if (!Castor::AssetMetaSerializer::Save(updatedMeta, metaPath)) {
        return false;
    }
    assetMetas[NormalizePath(updatedMeta.assetPath)] = updatedMeta;

    if (reimport) {
        return ReimportAsset(updatedMeta.assetPath);
    }
    return true;
}

AssetSyncReport ModuleResources::SyncAssets() {
    AssetSyncReport report;

    std::error_code ec;
    std::filesystem::create_directories(libraryRoot, ec);
    std::filesystem::create_directories(std::filesystem::path(libraryRoot) / "Meshes", ec);
    std::filesystem::create_directories(std::filesystem::path(libraryRoot) / "Textures", ec);
    std::filesystem::create_directories(std::filesystem::path(libraryRoot) / "Models", ec);

    if (!std::filesystem::exists(assetsRoot, ec)) {
        LOG("[ModuleResources Warning] Assets directory '{}' does not exist; creating empty directory.", assetsRoot);
        std::filesystem::create_directories(assetsRoot, ec);
        lastSyncReport = report;
        return report;
    }

    LOG("[ModuleResources] Scanning '{}' and syncing '{}'...", assetsRoot, libraryRoot);

    std::vector<std::string> textureFiles;
    std::vector<std::string> meshFiles;
    std::vector<std::string> modelFiles;

    for (const auto& entry : std::filesystem::recursive_directory_iterator(assetsRoot, ec)) {
        if (ec || !entry.is_regular_file()) continue;

        std::filesystem::path p = entry.path();
        std::string ext = p.extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
        if (ext == ".meta") continue;

        Castor::ResourceType type = Castor::AssetMetaSerializer::DetectAssetType(p.string());
        if (type == Castor::ResourceType::Unknown) continue;

        ++report.scannedFiles;
        std::string normalizedFile = p.lexically_normal().generic_string();

        if (type == Castor::ResourceType::Texture) {
            textureFiles.push_back(normalizedFile);
        } else if (type == Castor::ResourceType::Mesh) {
            meshFiles.push_back(normalizedFile);
        } else if (type == Castor::ResourceType::Model) {
            modelFiles.push_back(normalizedFile);
        }
    }

    auto processAssetList = [&](const std::vector<std::string>& files) {
        for (const auto& file : files) {
            std::string metaPath = Castor::AssetMetaSerializer::GetMetaPath(file);
            bool metaExisted = std::filesystem::exists(metaPath);

            Castor::AssetMeta existingMeta;
            bool needCompile = true;
            if (metaExisted && Castor::AssetMetaSerializer::Load(metaPath, existingMeta)) {
                needCompile = NeedsCompilation(existingMeta, file);
            }

            if (!metaExisted) {
                ++report.newMetasCreated;
            }

            if (ImportAsset(file, false)) {
                if (needCompile) {
                    ++report.compiledAssets;
                } else {
                    ++report.upToDateAssets;
                }
            } else {
                ++report.failedAssets;
            }
        }
    };

    // Compile Textures & standalone Meshes before Models so Model manifests link to valid .ctex binaries
    processAssetList(textureFiles);
    processAssetList(meshFiles);
    processAssetList(modelFiles);

    lastSyncReport = report;
    LOG("[ModuleResources] Sync complete: {} scanned | {} new .meta | {} compiled -> Library | {} up-to-date | {} failed",
        report.scannedFiles, report.newMetasCreated, report.compiledAssets, report.upToDateAssets, report.failedAssets);

    return report;
}

AssetSyncReport ModuleResources::RegenerateLibrary() {
    LOG("[ModuleResources] Regenerating '{}' from '{}' + .meta files...", libraryRoot, assetsRoot);
    std::error_code ec;
    std::filesystem::remove_all(libraryRoot, ec);
    return SyncAssets();
}

std::shared_ptr<Castor::ResourceTexture> ModuleResources::GetOrLoadTexture(const std::string& filePath) {
    if (filePath.empty()) return nullptr;

    std::string key = NormalizePath(filePath);
    Castor::UID foundUID = FindUIDByPath(filePath);
    if (foundUID == Castor::INVALID_UID) {
        foundUID = FindUIDByLibraryPath(filePath);
    }
    // Una imagen de /Assets aun sin importar se compila primero a .ctex: nunca se carga el PNG/TGA en runtime
    if (foundUID == Castor::INVALID_UID &&
        Castor::AssetMetaSerializer::DetectAssetType(filePath) == Castor::ResourceType::Texture &&
        ImportAsset(filePath, false)) {
        foundUID = FindUIDByPath(filePath);
    }
    if (foundUID != Castor::INVALID_UID) {
        if (auto existing = GetTextureResource(foundUID)) {
            if (!existing->IsLoadedInMemory()) {
                existing->LoadInMemory();
            }
            return existing;
        }
    }

    Castor::UID uid = Castor::UUID::Generate();
    auto res = std::make_shared<Castor::ResourceTexture>(uid);
    res->SetAssetsFile(filePath);
    res->SetName(std::filesystem::path(filePath).filename().string());

    std::string ext = std::filesystem::path(filePath).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
    if (ext == ".ctex") {
        res->SetLibraryFile(filePath);
    }

    if (!res->LoadInMemory()) {
        LOG("[ModuleResources Error] Failed to load texture resource '{}'", filePath);
        return nullptr;
    }

    resources[uid] = res;
    pathToUID[key] = uid;

    LOG("[ModuleResources] Registered Texture '{}' (UID: {})", res->GetName(), Castor::UUID::ToHexString(uid));
    return res;
}

std::shared_ptr<Castor::ResourceMesh> ModuleResources::GetOrLoadMesh(const std::string& filePath) {
    if (filePath.empty()) return nullptr;

    std::string key = NormalizePath(filePath);
    Castor::UID foundUID = FindUIDByPath(filePath);
    if (foundUID == Castor::INVALID_UID) {
        foundUID = FindUIDByLibraryPath(filePath);
    }
    if (foundUID != Castor::INVALID_UID) {
        if (auto existing = GetMeshResource(foundUID)) {
            if (!existing->IsLoadedInMemory()) {
                existing->LoadInMemory();
            }
            return existing;
        }
    }

    Castor::UID uid = Castor::UUID::Generate();
    auto res = std::make_shared<Castor::ResourceMesh>(uid);
    res->SetAssetsFile(filePath);
    res->SetLibraryFile(filePath);
    res->SetName(std::filesystem::path(filePath).stem().string());

    if (!res->LoadInMemory()) {
        LOG("[ModuleResources Error] Failed to load mesh resource '{}'", filePath);
        return nullptr;
    }

    resources[uid] = res;
    pathToUID[key] = uid;

    LOG("[ModuleResources] Registered Mesh '{}' (UID: {})", res->GetName(), Castor::UUID::ToHexString(uid));
    return res;
}

std::shared_ptr<Castor::ResourceMesh> ModuleResources::GetOrRegisterMesh(const std::string& keyOrPath,
                                                                       std::shared_ptr<Mesh> mesh,
                                                                       Castor::ProceduralPrimitiveKind kind,
                                                                       const std::string& libraryPath) {
    std::string key = NormalizePath(keyOrPath);
    if (!key.empty()) {
        auto it = pathToUID.find(key);
        if (it != pathToUID.end()) {
            if (auto existing = GetMeshResource(it->second)) {
                if (!existing->IsLoadedInMemory()) {
                    if (mesh) {
                        existing->SetMesh(mesh);
                    } else {
                        existing->LoadInMemory();
                    }
                }
                return existing;
            }
        }
    }

    Castor::UID uid = Castor::UUID::Generate();
    auto res = std::make_shared<Castor::ResourceMesh>(uid);
    res->SetAssetsFile(keyOrPath);
    if (!libraryPath.empty()) {
        res->SetLibraryFile(libraryPath);
        libraryToUID[NormalizePath(libraryPath)] = uid;
    }
    res->SetProceduralPrimitive(kind);
    if (mesh) {
        res->SetMesh(mesh);
    } else {
        res->LoadInMemory();
    }

    resources[uid] = res;
    if (!key.empty()) {
        pathToUID[key] = uid;
    }

    LOG("[ModuleResources] Registered Mesh '{}' (UID: {})", res->GetName(), Castor::UUID::ToHexString(uid));
    return res;
}

std::shared_ptr<Castor::ResourceMesh> ModuleResources::GetOrCreateProceduralMesh(Castor::ProceduralPrimitiveKind kind) {
    std::string key;
    std::shared_ptr<Mesh> created;

    switch (kind) {
        case Castor::ProceduralPrimitiveKind::CubeIndexed: key = "Primitive::CubeIndexed"; break;
        case Castor::ProceduralPrimitiveKind::CubeArrays:  key = "Primitive::CubeArrays";  break;
        case Castor::ProceduralPrimitiveKind::Sphere:      key = "Primitive::Sphere";      break;
        case Castor::ProceduralPrimitiveKind::Pyramid:     key = "Primitive::Pyramid";     break;
        case Castor::ProceduralPrimitiveKind::Cylinder:    key = "Primitive::Cylinder";    break;
        default: return nullptr;
    }

    if (Castor::UID existingUID = FindUIDByPath(key); existingUID != Castor::INVALID_UID) {
        if (auto existing = GetMeshResource(existingUID)) {
            if (!existing->IsLoadedInMemory()) {
                existing->LoadInMemory();
            }
            return existing;
        }
    }

    switch (kind) {
        case Castor::ProceduralPrimitiveKind::CubeIndexed: created = PrimitiveLibrary::CreateCubeIndexed(1.0f); break;
        case Castor::ProceduralPrimitiveKind::CubeArrays:  created = PrimitiveLibrary::CreateCubeArrays(1.0f); break;
        case Castor::ProceduralPrimitiveKind::Sphere:      created = PrimitiveLibrary::CreateSphere(0.8f, 24, 32); break;
        case Castor::ProceduralPrimitiveKind::Pyramid:     created = PrimitiveLibrary::CreatePyramid(1.0f, 1.2f); break;
        case Castor::ProceduralPrimitiveKind::Cylinder:    created = PrimitiveLibrary::CreateCylinder(0.6f, 1.2f, 24); break;
        default: break;
    }

    if (!created) return nullptr;
    return GetOrRegisterMesh(key, created, kind);
}

std::shared_ptr<Castor::Resource> ModuleResources::AcquireResource(Castor::UID uid) {
    auto res = GetResource(uid);
    if (!res) return nullptr;

    if (!res->IsLoadedInMemory()) {
        res->LoadInMemory();
    }
    res->IncrementReference();
    return res;
}

std::shared_ptr<Castor::ResourceMesh> ModuleResources::AcquireMesh(Castor::UID uid) {
    auto res = AcquireResource(uid);
    if (res && res->GetType() == Castor::ResourceType::Mesh) {
        return std::static_pointer_cast<Castor::ResourceMesh>(res);
    }
    return nullptr;
}

std::shared_ptr<Castor::ResourceTexture> ModuleResources::AcquireTexture(Castor::UID uid) {
    auto res = AcquireResource(uid);
    if (res && res->GetType() == Castor::ResourceType::Texture) {
        return std::static_pointer_cast<Castor::ResourceTexture>(res);
    }
    return nullptr;
}

void ModuleResources::ReleaseResource(Castor::UID uid) {
    auto res = GetResource(uid);
    if (!res) return;

    res->DecrementReference();
    if (res->GetReferenceCount() == 0) {
        res->UnloadFromMemory();
    }
}

void ModuleResources::UnloadUnusedResources() {
    for (auto& [uid, res] : resources) {
        if (res && res->GetReferenceCount() == 0 && res->IsLoadedInMemory()) {
            res->UnloadFromMemory();
        }
    }
}

bool ModuleResources::RemoveResource(Castor::UID uid) {
    auto it = resources.find(uid);
    if (it == resources.end()) return false;

    if (it->second) {
        it->second->UnloadFromMemory();
    }

    for (auto pIt = pathToUID.begin(); pIt != pathToUID.end(); ) {
        if (pIt->second == uid) pIt = pathToUID.erase(pIt);
        else ++pIt;
    }
    for (auto lIt = libraryToUID.begin(); lIt != libraryToUID.end(); ) {
        if (lIt->second == uid) lIt = libraryToUID.erase(lIt);
        else ++lIt;
    }
    resources.erase(it);
    return true;
}

bool ModuleResources::DeleteAssetAndLibrary(const std::string& assetPath) {
    std::string normKey = NormalizePath(assetPath);
    std::string metaPath = Castor::AssetMetaSerializer::GetMetaPath(assetPath);
    std::error_code ec;

    Castor::AssetMeta metaCopy;
    bool hasMeta = false;
    if (const auto* meta = FindAssetMeta(assetPath)) {
        metaCopy = *meta;
        hasMeta = true;
    } else if (std::filesystem::exists(metaPath, ec)) {
        hasMeta = Castor::AssetMetaSerializer::Load(metaPath, metaCopy);
    }

    auto detachSceneUID = [&](Castor::UID uid) {
        if (uid == Castor::INVALID_UID || !App || !App->GetRootGameObject()) return;
        std::function<void(GameObject*)> walk = [&](GameObject* go) {
            if (!go) return;
            if (auto* mc = go->GetComponent<ComponentMesh>()) {
                if (mc->GetResourceUID() == uid) {
                    mc->SetMesh(nullptr);
                }
            }
            if (auto* tc = go->GetComponent<ComponentTexture>()) {
                if (tc->GetResourceUID() == uid) {
                    tc->SetTexture(nullptr);
                }
            }
            for (const auto& ch : go->GetChildren()) {
                walk(ch.get());
            }
        };
        walk(App->GetRootGameObject());
    };

    if (hasMeta) {
        if (!metaCopy.libraryFile.empty() && std::filesystem::exists(metaCopy.libraryFile, ec)) {
            std::filesystem::remove(metaCopy.libraryFile, ec);
            LOG("[ModuleResources] Deleted Library binary: '{}'", metaCopy.libraryFile);
        }
        for (const auto& sm : metaCopy.subMeshes) {
            detachSceneUID(sm.uid);
            if (!sm.libraryFile.empty() && std::filesystem::exists(sm.libraryFile, ec)) {
                std::filesystem::remove(sm.libraryFile, ec);
                LOG("[ModuleResources] Deleted Library sub-mesh: '{}'", sm.libraryFile);
            }
            if (sm.uid != Castor::INVALID_UID) {
                RemoveResource(sm.uid);
            }
        }
        detachSceneUID(metaCopy.uid);
        if (metaCopy.uid != Castor::INVALID_UID) {
            RemoveResource(metaCopy.uid);
        }
        assetMetas.erase(normKey);
    }

    if (std::filesystem::exists(metaPath, ec)) {
        std::filesystem::remove(metaPath, ec);
        LOG("[ModuleResources] Deleted .meta: '{}'", metaPath);
    }

    if (std::filesystem::exists(assetPath, ec)) {
        if (std::filesystem::is_directory(assetPath, ec)) {
            std::vector<std::string> children;
            for (const auto& entry : std::filesystem::directory_iterator(assetPath, ec)) {
                if (!ec) {
                    children.push_back(entry.path().lexically_normal().generic_string());
                }
            }
            for (const auto& child : children) {
                std::string ext = std::filesystem::path(child).extension().string();
                std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
                if (ext != ".meta") {
                    DeleteAssetAndLibrary(child);
                }
            }
            std::filesystem::remove_all(assetPath, ec);
            LOG("[ModuleResources] Deleted directory and associated Library entries: '{}'", assetPath);
            return !std::filesystem::exists(assetPath, ec);
        }
        bool removed = std::filesystem::remove(assetPath, ec);
        if (removed) {
            LOG("[ModuleResources] Deleted asset: '{}'", assetPath);
        }
        return removed;
    }
    return false;
}

size_t ModuleResources::GetLoadedResourceCount() const {
    size_t count = 0;
    for (const auto& [uid, res] : resources) {
        if (res && res->IsLoadedInMemory()) {
            ++count;
        }
    }
    return count;
}

uint32_t ModuleResources::GetTotalReferenceCount() const {
    uint32_t total = 0;
    for (const auto& [uid, res] : resources) {
        if (res) {
            total += res->GetReferenceCount();
        }
    }
    return total;
}
