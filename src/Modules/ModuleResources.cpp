#include "Modules/ModuleResources.h"
#include "Renderer/PrimitiveLibrary.h"
#include "Core/Globals.h"
#include <algorithm>
#include <filesystem>

ModuleResources::ModuleResources() = default;

ModuleResources::~ModuleResources() {
    CleanUp();
}

bool ModuleResources::Init() {
    LOG("Initializing Resource Manager (UUID + Reference Counting)...");
    isCleanedUp = false;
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
    return true;
}

std::string ModuleResources::NormalizePath(const std::string& path) {
    if (path.empty()) return {};

    // Preserve virtual/procedural keys such as "Primitive::CubeIndexed"
    if (path.find("::") != std::string::npos) {
        return path;
    }

    std::error_code ec;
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

std::shared_ptr<Castor::ResourceTexture> ModuleResources::GetOrLoadTexture(const std::string& filePath) {
    if (filePath.empty()) return nullptr;

    std::string key = NormalizePath(filePath);
    auto it = pathToUID.find(key);
    if (it != pathToUID.end()) {
        if (auto existing = GetTextureResource(it->second)) {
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
    auto it = pathToUID.find(key);
    if (it != pathToUID.end()) {
        if (auto existing = GetMeshResource(it->second)) {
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
        case Castor::ProceduralPrimitiveKind::CubeIndexed:
            key = "Primitive::CubeIndexed";
            break;
        case Castor::ProceduralPrimitiveKind::CubeArrays:
            key = "Primitive::CubeArrays";
            break;
        case Castor::ProceduralPrimitiveKind::Sphere:
            key = "Primitive::Sphere";
            break;
        case Castor::ProceduralPrimitiveKind::Pyramid:
            key = "Primitive::Pyramid";
            break;
        case Castor::ProceduralPrimitiveKind::Cylinder:
            key = "Primitive::Cylinder";
            break;
        default:
            return nullptr;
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
        if (pIt->second == uid) {
            pIt = pathToUID.erase(pIt);
        } else {
            ++pIt;
        }
    }
    resources.erase(it);
    return true;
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
