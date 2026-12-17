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

    // Carga un modelo (FBX, OBJ... compilado a /Library, o un .cmodel / .cmesh) e instancia sus GameObjects
    bool LoadModel(const std::string& filePath);

    // Get the most recently loaded model
    const std::shared_ptr<LoadedModel>& GetCurrentModel() const { return currentModel; }

    // Get the root GameObject of the current model in the scene hierarchy
    GameObject* GetModelGameObject() const { return currentModel ? currentModel->modelGameObject : nullptr; }

    // Get all loaded models
    const std::vector<std::shared_ptr<LoadedModel>>& GetLoadedModels() const { return loadedModels; }

    // Library versions for logging and editor display
    const std::string& GetAssimpVersion() const { return assimpVersion; }
    const std::string& GetDevILVersion() const { return devilVersion; }

    // Clear all loaded models and their scene GameObjects
    void ClearModels();

    // La escena se ha vaciado o recargado: los GameObjects de los modelos ya no existen
    void ForgetSceneObjects();

    // UV coordinates flipping
    bool GetFlipUVs() const { return flipUVs; }
    void SetFlipUVs(bool flip);

    bool flipUVs = false;

private:
    std::shared_ptr<LoadedModel> currentModel = nullptr;
    std::vector<std::shared_ptr<LoadedModel>> loadedModels;

    std::string assimpVersion;
    std::string devilVersion;
    bool isCleanedUp = false;
};
