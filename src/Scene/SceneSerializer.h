#pragma once

#include <nlohmann/json.hpp>
#include <string>

class GameObject;

// Guarda y carga la escena (GameObjects + componentes) en formato JSON.
//
// Formato del archivo (.scene), version 2: lista plana de GameObjects en la que
// cada uno guarda su UID y el de su padre. El primero es el root (sin padre).
// {
//   "format": "CastorScene",
//   "version": 2,
//   "gameObjects": [
//     { "uid": "A1B2...", "parentUID": "", "name": "Scene", "active": true, "static": false,
//       "components": [ { "type": "Transform", "position": [x,y,z],
//                         "rotation": [x,y,z,w] (quaternion), "scale": [x,y,z] }, ... ] },
//     { "uid": "C3D4...", "parentUID": "A1B2...", "name": "Casa", ... },
//     ...
//   ]
// }
//
// Tambien se leen escenas de la version 1 (arbol anidado con rotacion en Euler).
// Los recursos (mallas y texturas) se referencian por su UID y, como respaldo,
// por su ruta en /Library o en /Assets.
class SceneSerializer {
public:
    static constexpr const char* FORMAT_NAME = "CastorScene";
    static constexpr int FORMAT_VERSION = 2;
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
    static void DeserializeComponents(GameObject* go, const nlohmann::ordered_json& goJson);
    static bool DeserializeFlatList(GameObject* root, const nlohmann::ordered_json& list);
    static void DeserializeNestedV1(GameObject* go, const nlohmann::ordered_json& goJson);
};
