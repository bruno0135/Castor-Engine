#pragma once

#include <nlohmann/json.hpp>
#include <string>

class GameObject;

// Guarda y carga la escena (arbol de GameObjects + componentes) en formato JSON.
//
// Formato del archivo (.scene):
// {
//   "format": "CastorScene",
//   "version": 1,
//   "root": {
//     "name": "Scene", "active": true, "static": false,
//     "components": [ { "type": "Transform", ... }, { "type": "Mesh", ... }, ... ],
//     "children":   [ { ...GameObject... }, ... ]
//   }
// }
//
// Los recursos (mallas y texturas) se referencian por su UID y, como respaldo,
// por su ruta en /Library o en /Assets, para poder reconstruirlos aunque el UID
// no este registrado en esta ejecucion.
class SceneSerializer {
public:
    static constexpr const char* FORMAT_NAME = "CastorScene";
    static constexpr int FORMAT_VERSION = 1;
    static constexpr const char* SCENE_EXTENSION = ".scene";

    // --- Disco ---
    static bool SaveToFile(const GameObject* root, const std::string& filePath);
    static bool LoadFromFile(GameObject* root, const std::string& filePath);

    // --- Memoria (util para guardar el estado antes de Play y restaurarlo en Stop) ---
    static std::string SaveToString(const GameObject* root);
    static bool LoadFromString(GameObject* root, const std::string& data);

    // --- JSON ---
    static nlohmann::ordered_json SerializeScene(const GameObject* root);
    // Vacia los hijos de 'root' y reconstruye la jerarquia descrita en 'sceneJson'
    static bool DeserializeScene(GameObject* root, const nlohmann::ordered_json& sceneJson);

private:
    static nlohmann::ordered_json SerializeGameObject(const GameObject* go);
    static void DeserializeGameObject(GameObject* go, const nlohmann::ordered_json& goJson);
};
