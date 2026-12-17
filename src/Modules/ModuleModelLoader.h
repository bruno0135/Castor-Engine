#pragma once

#include "Core/Module.h"
#include "Renderer/Mesh.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include <glm/glm.hpp>

class GameObject;
class Texture;

// Que representa un nodo del modelo, ademas de sus mallas
enum class ModelNodeType : uint8_t {
    Empty  = 0, // Nodo normal (puede tener mallas)
    Camera = 1, // Camara importada (si no se ignoran las camaras)
    Light  = 2  // Luz importada (si no se ignoran las luces): solo marcador, el motor no tiene luces
};

struct ModelNode {
    std::string name;
    glm::mat4 transform{1.0f};
    std::vector<unsigned int> meshIndices;
    std::vector<ModelNode> children;

    ModelNodeType type = ModelNodeType::Empty;
    float cameraFovDegrees = 60.0f; // FOV vertical
    float cameraNear = 0.1f;
    float cameraFar = 1000.0f;
};

struct LoadedModel {
    std::string name;
    std::string filePath;
    std::string directory;
    std::vector<std::shared_ptr<Mesh>> meshes;
    ModelNode rootNode;

    // Texturas del modelo y textura (indice en textures, -1 = ninguna) de cada malla
    std::vector<std::shared_ptr<Texture>> textures;
    std::vector<int32_t> meshTextureIndices;

    // Associated scene GameObject hierarchy and first diffuse texture
    GameObject* modelGameObject = nullptr;
    std::shared_ptr<Texture> diffuseTexture = nullptr;

    size_t totalVertices = 0;
    size_t totalFaces = 0;
    size_t totalIndices = 0;
};

class ModuleModelLoader : public Module {
public:
    ModuleModelLoader();
    ~ModuleModelLoader() override;

    bool Init() override;
    bool CleanUp() override;

    // Carga un modelo (FBX, OBJ... compilado a /Library, o un .cmodel / .cmesh), instancia sus
    // GameObjects bajo el root y devuelve el GameObject raiz creado (nullptr si falla).
    // El modulo no se queda con nada: mallas y texturas las poseen los componentes.
    GameObject* LoadModel(const std::string& filePath);

    // Library versions for logging and editor display
    const std::string& GetAssimpVersion() const { return assimpVersion; }
    const std::string& GetDevILVersion() const { return devilVersion; }

private:
    std::string assimpVersion;
    std::string devilVersion;
    bool isCleanedUp = false;
};
