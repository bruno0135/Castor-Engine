#include "SceneSerializer.h"
#include "Scene/GameObject.h"
#include "Scene/ComponentTransform.h"
#include "Scene/ComponentMesh.h"
#include "Scene/ComponentTexture.h"
#include "Scene/CameraComponent.h"
#include "Core/Application.h"
#include "Modules/ModuleResources.h"
#include "Resources/UUID.h"
#include <filesystem>
#include <fstream>
#include <functional>
#include <unordered_map>

using json = nlohmann::ordered_json;

namespace {

    // ---------------------------------------------------------------------
    // Helpers de conversion
    // ---------------------------------------------------------------------
    json Vec3ToJson(const glm::vec3& v) { return json::array({ v.x, v.y, v.z }); }
    json Vec4ToJson(const glm::vec4& v) { return json::array({ v.x, v.y, v.z, v.w }); }

    glm::vec3 JsonToVec3(const json& j, const glm::vec3& fallback) {
        if (!j.is_array() || j.size() < 3) return fallback;
        return { j[0].get<float>(), j[1].get<float>(), j[2].get<float>() };
    }

    glm::vec4 JsonToVec4(const json& j, const glm::vec4& fallback) {
        if (!j.is_array() || j.size() < 4) return fallback;
        return { j[0].get<float>(), j[1].get<float>(), j[2].get<float>(), j[3].get<float>() };
    }

    // Quaternion como [x, y, z, w]
    json QuatToJson(const glm::quat& q) { return json::array({ q.x, q.y, q.z, q.w }); }

    glm::quat JsonToQuat(const json& j) {
        if (!j.is_array() || j.size() < 4) return glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
        return glm::quat(j[3].get<float>(), j[0].get<float>(), j[1].get<float>(), j[2].get<float>());
    }

    std::string UIDToJson(Castor::UID uid) {
        return uid == Castor::INVALID_UID ? std::string() : Castor::UUID::ToHexString(uid);
    }

    Castor::UID JsonToUID(const json& j, const char* key) {
        if (!j.contains(key) || !j[key].is_string()) return Castor::INVALID_UID;
        const std::string hex = j[key].get<std::string>();
        return hex.empty() ? Castor::INVALID_UID : Castor::UUID::FromHexString(hex);
    }

    std::string ProceduralKindToString(Castor::ProceduralPrimitiveKind kind) {
        switch (kind) {
            case Castor::ProceduralPrimitiveKind::CubeIndexed: return "CubeIndexed";
            case Castor::ProceduralPrimitiveKind::CubeArrays:  return "CubeArrays";
            case Castor::ProceduralPrimitiveKind::Sphere:      return "Sphere";
            case Castor::ProceduralPrimitiveKind::Pyramid:     return "Pyramid";
            case Castor::ProceduralPrimitiveKind::Cylinder:    return "Cylinder";
            default:                                           return "None";
        }
    }

    Castor::ProceduralPrimitiveKind StringToProceduralKind(const std::string& s) {
        if (s == "CubeIndexed") return Castor::ProceduralPrimitiveKind::CubeIndexed;
        if (s == "CubeArrays")  return Castor::ProceduralPrimitiveKind::CubeArrays;
        if (s == "Sphere")      return Castor::ProceduralPrimitiveKind::Sphere;
        if (s == "Pyramid")     return Castor::ProceduralPrimitiveKind::Pyramid;
        if (s == "Cylinder")    return Castor::ProceduralPrimitiveKind::Cylinder;
        return Castor::ProceduralPrimitiveKind::None;
    }

    template<typename T>
    T Value(const json& j, const char* key, const T& fallback) {
        if (!j.is_object() || !j.contains(key) || j[key].is_null()) return fallback;
        try {
            return j[key].get<T>();
        } catch (const json::exception&) {
            return fallback;
        }
    }

    ModuleResources* Resources() {
        return (App && App->resources) ? App->resources : nullptr;
    }

    // ---------------------------------------------------------------------
    // Serializacion de componentes
    // ---------------------------------------------------------------------
    json SerializeTransform(const ComponentTransform* t) {
        return {
            { "type", "Transform" },
            { "active", t->IsActive() },
            { "position", Vec3ToJson(t->GetPosition()) },
            { "rotation", QuatToJson(t->GetRotation()) },
            { "eulerDegrees", Vec3ToJson(t->GetEulerAngles()) }, // solo para el Inspector
            { "scale", Vec3ToJson(t->GetScale()) }
        };
    }

    json SerializeMesh(const ComponentMesh* m) {
        json j = {
            { "type", "Mesh" },
            { "active", m->IsActive() },
            { "meshName", m->GetMeshName() },
            { "resourceUID", UIDToJson(m->GetResourceUID()) },
            { "showVertexNormals", m->showVertexNormals },
            { "showFaceNormals", m->showFaceNormals },
            { "normalLineLength", m->normalLineLength },
            { "showAABB", m->showAABB },
            { "showOBB", m->showOBB },
            { "aabbColor", Vec4ToJson(m->aabbColor) },
            { "obbColor", Vec4ToJson(m->obbColor) }
        };

        if (auto res = m->GetResource()) {
            j["assetsFile"] = res->GetAssetsFile();
            j["libraryFile"] = res->GetLibraryFile();
            j["primitive"] = ProceduralKindToString(res->GetProceduralPrimitive());
        } else if (m->HasMesh()) {
            LOG("[SceneSerializer] Warning: '{}' has a mesh without resource; it cannot be restored from disk.",
                m->GetOwner() ? m->GetOwner()->GetName() : std::string("?"));
        }
        return j;
    }

    json SerializeTexture(const ComponentTexture* t) {
        json j = {
            { "type", "Texture" },
            { "active", t->IsActive() },
            { "resourceUID", UIDToJson(t->GetResourceUID()) },
            { "path", t->GetPath() },
            { "useCheckerboard", t->useCheckerboard }
        };
        if (auto res = t->GetResource()) {
            j["assetsFile"] = res->GetAssetsFile();
            j["libraryFile"] = res->GetLibraryFile();
        }
        return j;
    }

    json SerializeCamera(const CameraComponent* c) {
        return {
            { "type", "Camera" },
            { "active", c->IsActive() },
            { "fov", c->GetFOV() },
            { "near", c->GetNearPlane() },
            { "far", c->GetFarPlane() },
            { "aspectRatio", c->GetAspectRatio() },
            { "orthographic", c->IsOrthographic() },
            { "orthoSize", c->GetOrthoSize() },
            { "matchViewportAspectRatio", c->IsMatchingViewportAspectRatio() },
            { "showFrustum", c->showFrustum },
            { "frustumColor", Vec4ToJson(c->frustumColor) }
        };
    }

    // ---------------------------------------------------------------------
    // Resolucion de recursos al cargar
    // ---------------------------------------------------------------------
    std::shared_ptr<Castor::ResourceMesh> ResolveMesh(const json& j) {
        ModuleResources* res = Resources();
        if (!res) return nullptr;

        // 1. Por UID (mallas registradas desde .meta o ya cargadas en esta sesion)
        const Castor::UID uid = JsonToUID(j, "resourceUID");
        if (uid != Castor::INVALID_UID) {
            if (auto mesh = res->GetMeshResource(uid)) return mesh;
        }

        // 2. Primitivas procedurales
        const auto kind = StringToProceduralKind(Value<std::string>(j, "primitive", "None"));
        if (kind != Castor::ProceduralPrimitiveKind::None) {
            if (auto mesh = res->GetOrCreateProceduralMesh(kind)) return mesh;
        }

        // 3. Binario de /Library (.cmesh)
        const std::string libraryFile = Value<std::string>(j, "libraryFile", "");
        if (!libraryFile.empty() && std::filesystem::exists(libraryFile)) {
            if (auto mesh = res->GetOrLoadMesh(libraryFile)) return mesh;
        }

        // 4. Ruta/clave en /Assets (p. ej. "Assets/Model.fbx#Mesh_2")
        const std::string assetsFile = Value<std::string>(j, "assetsFile", "");
        if (!assetsFile.empty()) {
            if (Castor::UID byPath = res->FindUIDByPath(assetsFile); byPath != Castor::INVALID_UID) {
                if (auto mesh = res->GetMeshResource(byPath)) return mesh;
            }

            // Sub-malla de un modelo importado: buscar su .cmesh en el .meta del modelo
            const size_t hashPos = assetsFile.find("#Mesh_");
            if (hashPos != std::string::npos) {
                const std::string modelPath = assetsFile.substr(0, hashPos);
                size_t index = 0;
                try {
                    index = static_cast<size_t>(std::stoul(assetsFile.substr(hashPos + 6)));
                } catch (...) {
                    index = static_cast<size_t>(-1);
                }
                if (const Castor::AssetMeta* meta = res->FindAssetMeta(modelPath)) {
                    if (index < meta->subMeshes.size()) {
                        const auto& sub = meta->subMeshes[index];
                        if (auto mesh = res->GetMeshResource(sub.uid)) return mesh;
                        if (!sub.libraryFile.empty() && std::filesystem::exists(sub.libraryFile)) {
                            if (auto mesh = res->GetOrLoadMesh(sub.libraryFile)) return mesh;
                        }
                    }
                }
            } else if (std::filesystem::exists(assetsFile)) {
                if (auto mesh = res->GetOrLoadMesh(assetsFile)) return mesh;
            }
        }
        return nullptr;
    }

    std::shared_ptr<Castor::ResourceTexture> ResolveTexture(const json& j) {
        ModuleResources* res = Resources();
        if (!res) return nullptr;

        const Castor::UID uid = JsonToUID(j, "resourceUID");
        if (uid != Castor::INVALID_UID) {
            if (auto tex = res->GetTextureResource(uid)) return tex;
        }

        for (const char* key : { "libraryFile", "assetsFile", "path" }) {
            const std::string file = Value<std::string>(j, key, "");
            if (!file.empty() && std::filesystem::exists(file)) {
                if (auto tex = res->GetOrLoadTexture(file)) return tex;
            }
        }
        return nullptr;
    }

    // ---------------------------------------------------------------------
    // Deserializacion de componentes
    // ---------------------------------------------------------------------
    void DeserializeTransform(GameObject* go, const json& j) {
        ComponentTransform* t = go->GetTransform();
        if (!t) return;
        t->SetPosition(JsonToVec3(Value<json>(j, "position", json()), glm::vec3(0.0f)));

        const json rotation = Value<json>(j, "rotation", json());
        if (rotation.is_array() && rotation.size() == 3) {
            // Escenas v1: rotacion en Euler XYZ (grados)
            t->SetEulerAngles(JsonToVec3(rotation, glm::vec3(0.0f)));
        } else {
            t->SetRotation(JsonToQuat(rotation));
            const json euler = Value<json>(j, "eulerDegrees", json());
            // Los Euler guardados solo se usan si corresponden al mismo quaternion
            if (euler.is_array()) {
                const glm::vec3 deg = JsonToVec3(euler, glm::vec3(0.0f));
                if (std::abs(glm::dot(ComponentTransform::EulerToQuat(deg), t->GetRotation())) > 0.9999f) {
                    t->SetEulerAngles(deg);
                }
            }
        }

        t->SetScale(JsonToVec3(Value<json>(j, "scale", json()), glm::vec3(1.0f)));
        t->SetActive(Value<bool>(j, "active", true));
    }

    void DeserializeMesh(GameObject* go, const json& j) {
        ComponentMesh* m = go->AddComponent<ComponentMesh>();
        if (!m) return;

        if (auto resMesh = ResolveMesh(j)) {
            m->SetResource(resMesh);
        } else if (j.contains("resourceUID") || j.contains("libraryFile") || j.contains("assetsFile")) {
            LOG("[SceneSerializer] Warning: could not resolve mesh resource for '{}' (UID: {}, library: '{}')",
                go->GetName(), Value<std::string>(j, "resourceUID", ""), Value<std::string>(j, "libraryFile", ""));
        }

        const std::string meshName = Value<std::string>(j, "meshName", "");
        if (!meshName.empty()) m->SetMeshName(meshName);

        m->showVertexNormals = Value<bool>(j, "showVertexNormals", false);
        m->showFaceNormals   = Value<bool>(j, "showFaceNormals", false);
        m->normalLineLength  = Value<float>(j, "normalLineLength", 0.15f);
        m->showAABB          = Value<bool>(j, "showAABB", false);
        m->showOBB           = Value<bool>(j, "showOBB", false);
        m->aabbColor = JsonToVec4(Value<json>(j, "aabbColor", json()), m->aabbColor);
        m->obbColor  = JsonToVec4(Value<json>(j, "obbColor", json()), m->obbColor);
        m->SetActive(Value<bool>(j, "active", true));
    }

    void DeserializeTexture(GameObject* go, const json& j) {
        ComponentTexture* t = go->AddComponent<ComponentTexture>();
        if (!t) return;

        if (auto resTex = ResolveTexture(j)) {
            t->SetResource(resTex);
        } else {
            const std::string path = Value<std::string>(j, "path", "");
            if (!path.empty() && std::filesystem::exists(path)) {
                t->LoadTexture(path);
            } else if (!path.empty() || JsonToUID(j, "resourceUID") != Castor::INVALID_UID) {
                LOG("[SceneSerializer] Warning: could not resolve texture for '{}' (path: '{}')", go->GetName(), path);
            }
        }

        t->useCheckerboard = Value<bool>(j, "useCheckerboard", false);
        t->SetActive(Value<bool>(j, "active", true));
    }

    void DeserializeCamera(GameObject* go, const json& j) {
        CameraComponent* c = go->AddComponent<CameraComponent>();
        if (!c) return;

        c->SetNearPlane(Value<float>(j, "near", c->GetNearPlane()));
        c->SetFarPlane(Value<float>(j, "far", c->GetFarPlane()));
        c->SetFOV(Value<float>(j, "fov", c->GetFOV()));
        c->SetAspectRatio(Value<float>(j, "aspectRatio", c->GetAspectRatio()));
        c->SetOrthoSize(Value<float>(j, "orthoSize", c->GetOrthoSize()));
        c->SetOrthographic(Value<bool>(j, "orthographic", false));
        c->SetMatchViewportAspectRatio(Value<bool>(j, "matchViewportAspectRatio", true));
        c->showFrustum = Value<bool>(j, "showFrustum", true);
        c->frustumColor = JsonToVec4(Value<json>(j, "frustumColor", json()), c->frustumColor);
        c->SetActive(Value<bool>(j, "active", true));
    }

} // namespace

// -------------------------------------------------------------------------
// GameObject
// -------------------------------------------------------------------------
json SceneSerializer::SerializeGameObject(const GameObject* go) {
    json j;
    j["uid"] = UIDToJson(go->GetUID());
    j["parentUID"] = go->GetParent() ? UIDToJson(go->GetParent()->GetUID()) : std::string();
    j["name"] = go->GetName();
    j["active"] = go->IsActive();
    j["static"] = go->IsStatic();

    json components = json::array();
    for (const auto& comp : go->GetAllComponents()) {
        if (!comp) continue;
        if (auto* t = dynamic_cast<const ComponentTransform*>(comp.get())) {
            components.push_back(SerializeTransform(t));
        } else if (auto* m = dynamic_cast<const ComponentMesh*>(comp.get())) {
            components.push_back(SerializeMesh(m));
        } else if (auto* tex = dynamic_cast<const ComponentTexture*>(comp.get())) {
            components.push_back(SerializeTexture(tex));
        } else if (auto* cam = dynamic_cast<const CameraComponent*>(comp.get())) {
            components.push_back(SerializeCamera(cam));
        } else {
            LOG("[SceneSerializer] Warning: component '{}' on '{}' is not serializable, skipped.",
                comp->GetTypeName(), go->GetName());
        }
    }
    j["components"] = std::move(components);
    return j;
}

void SceneSerializer::DeserializeComponents(GameObject* go, const json& j) {
    go->SetName(Value<std::string>(j, "name", go->GetName()));
    go->SetStatic(Value<bool>(j, "static", false));

    if (j.contains("components") && j["components"].is_array()) {
        for (const json& c : j["components"]) {
            const std::string type = Value<std::string>(c, "type", "");
            if (type == "Transform")    DeserializeTransform(go, c);
            else if (type == "Mesh")    DeserializeMesh(go, c);
            else if (type == "Texture") DeserializeTexture(go, c);
            else if (type == "Camera")  DeserializeCamera(go, c);
            else LOG("[SceneSerializer] Warning: unknown component type '{}' on '{}'", type, go->GetName());
        }
    }
    go->SetActive(Value<bool>(j, "active", true));
}

bool SceneSerializer::DeserializeFlatList(GameObject* root, const json& list) {
    if (!list.is_array() || list.empty()) {
        LOG("[SceneSerializer] Error: scene has no GameObjects.");
        return false;
    }

    // Los padres siempre se guardan antes que sus hijos (recorrido en preorden),
    // pero se resuelve por UID con un mapa para no depender de ello del todo.
    std::unordered_map<Castor::UID, GameObject*> byUID;
    for (const json& goJson : list) {
        const Castor::UID uid = JsonToUID(goJson, "uid");
        const Castor::UID parentUID = JsonToUID(goJson, "parentUID");

        GameObject* go = nullptr;
        if (parentUID == Castor::INVALID_UID) {
            go = root; // el root de la escena
        } else {
            auto it = byUID.find(parentUID);
            GameObject* parent = (it != byUID.end()) ? it->second : root;
            if (it == byUID.end()) {
                LOG("[SceneSerializer] Warning: parent of '{}' not found, attached to the root.",
                    Value<std::string>(goJson, "name", "?"));
            }
            go = parent->CreateChild(Value<std::string>(goJson, "name", "GameObject"));
        }

        if (uid != Castor::INVALID_UID && !byUID.contains(uid)) {
            go->SetUID(uid);
        }
        byUID[go->GetUID()] = go;
        DeserializeComponents(go, goJson);
    }
    return true;
}

void SceneSerializer::DeserializeNestedV1(GameObject* go, const json& j) {
    DeserializeComponents(go, j);
    if (j.contains("children") && j["children"].is_array()) {
        for (const json& childJson : j["children"]) {
            DeserializeNestedV1(go->CreateChild(Value<std::string>(childJson, "name", "GameObject")), childJson);
        }
    }
}

// -------------------------------------------------------------------------
// Escena
// -------------------------------------------------------------------------
json SceneSerializer::SerializeScene(const GameObject* root) {
    json list = json::array();
    std::function<void(const GameObject*)> collect = [&](const GameObject* go) {
        list.push_back(SerializeGameObject(go));
        for (const auto& child : go->GetChildren()) {
            collect(child.get());
        }
    };
    if (root) collect(root);

    json scene;
    scene["format"] = FORMAT_NAME;
    scene["version"] = FORMAT_VERSION;
    scene["gameObjects"] = std::move(list);
    return scene;
}

bool SceneSerializer::DeserializeScene(GameObject* root, const json& sceneJson) {
    if (!root) return false;

    if (!sceneJson.is_object() || Value<std::string>(sceneJson, "format", "") != FORMAT_NAME) {
        LOG("[SceneSerializer] Error: data is not a Castor scene.");
        return false;
    }
    const int version = Value<int>(sceneJson, "version", 0);
    if (version > FORMAT_VERSION) {
        LOG("[SceneSerializer] Error: scene version {} is newer than supported version {}.", version, FORMAT_VERSION);
        return false;
    }
    const bool isV1 = version < 2;
    if (isV1 && (!sceneJson.contains("root") || !sceneJson["root"].is_object())) {
        LOG("[SceneSerializer] Error: scene has no root GameObject.");
        return false;
    }

    // Vaciar la escena actual (borrado recursivo de los hijos del root)
    while (root->GetChildCount() > 0) {
        root->DeleteChild(root->GetChild(root->GetChildCount() - 1));
    }
    // Quitar componentes extra del root (se conserva el Transform)
    std::vector<Component*> extra;
    for (const auto& comp : root->GetAllComponents()) {
        if (comp && comp->GetType() != ComponentType::Transform) extra.push_back(comp.get());
    }
    for (Component* comp : extra) root->RemoveComponent(comp);

    if (isV1) {
        DeserializeNestedV1(root, sceneJson["root"]);
        return true;
    }
    return DeserializeFlatList(root, Value<json>(sceneJson, "gameObjects", json()));
}

std::string SceneSerializer::SaveToString(const GameObject* root) {
    return SerializeScene(root).dump();
}

bool SceneSerializer::LoadFromString(GameObject* root, const std::string& data) {
    json j = json::parse(data, nullptr, false);
    if (j.is_discarded()) {
        LOG("[SceneSerializer] Error: invalid scene data in memory.");
        return false;
    }
    return DeserializeScene(root, j);
}

bool SceneSerializer::SaveToFile(const GameObject* root, const std::string& filePath) {
    if (!root || filePath.empty()) return false;

    std::error_code ec;
    const std::filesystem::path p(filePath);
    if (p.has_parent_path()) {
        std::filesystem::create_directories(p.parent_path(), ec);
    }

    // Escribir a un temporal y renombrar para no dejar un archivo a medias
    const std::string tmpPath = filePath + ".tmp";
    {
        std::ofstream out(tmpPath, std::ios::trunc);
        if (!out) {
            LOG("[SceneSerializer] Error: cannot open '{}' for writing.", tmpPath);
            return false;
        }
        out << SerializeScene(root).dump(2);
        if (!out) {
            LOG("[SceneSerializer] Error: failed writing '{}'.", tmpPath);
            return false;
        }
    }
    std::filesystem::rename(tmpPath, filePath, ec);
    if (ec) {
        // En Windows rename falla si el destino existe: reemplazar manualmente
        std::filesystem::remove(filePath, ec);
        ec.clear();
        std::filesystem::rename(tmpPath, filePath, ec);
        if (ec) {
            LOG("[SceneSerializer] Error: cannot replace '{}': {}", filePath, ec.message());
            return false;
        }
    }

    LOG("[SceneSerializer] Scene saved to '{}'", filePath);
    return true;
}

bool SceneSerializer::LoadFromFile(GameObject* root, const std::string& filePath) {
    std::ifstream in(filePath);
    if (!in) {
        LOG("[SceneSerializer] Error: cannot open scene '{}'.", filePath);
        return false;
    }

    json j = json::parse(in, nullptr, false);
    if (j.is_discarded()) {
        LOG("[SceneSerializer] Error: '{}' is not valid JSON.", filePath);
        return false;
    }

    if (!DeserializeScene(root, j)) {
        LOG("[SceneSerializer] Error: failed to load scene '{}'.", filePath);
        return false;
    }

    LOG("[SceneSerializer] Scene loaded from '{}'", filePath);
    return true;
}
