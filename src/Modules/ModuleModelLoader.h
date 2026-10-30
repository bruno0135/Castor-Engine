#pragma once

#include "Core/Module.h"
#include "Renderer/Mesh.h"
#include <memory>
#include <string>
#include <vector>
#include <glm/glm.hpp>

// Forward declarations to keep Assimp types lightweight
struct aiNode;
struct aiMesh;
struct aiScene;

struct ModelNode {
    std::string name;
    glm::mat4 transform{1.0f};
    std::vector<unsigned int> meshIndices;
    std::vector<ModelNode> children;
};

struct LoadedModel {
    std::string name;
    std::string filePath;
    std::string directory;
    std::vector<std::shared_ptr<Mesh>> meshes;
    ModelNode rootNode;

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

    // Load a 3D model file (FBX, OBJ, etc.) using Assimp
    bool LoadModel(const std::string& filePath);

    // Get the most recently loaded model
    const std::shared_ptr<LoadedModel>& GetCurrentModel() const { return currentModel; }

    // Get all loaded models
    const std::vector<std::shared_ptr<LoadedModel>>& GetLoadedModels() const { return loadedModels; }

    // Library versions for logging and editor display
    const std::string& GetAssimpVersion() const { return assimpVersion; }
    const std::string& GetDevILVersion() const { return devilVersion; }

    // Clear all loaded models
    void ClearModels();

private:
    void ProcessNode(const aiNode* node, const aiScene* scene, ModelNode& outNode, LoadedModel& model, int depth);
    std::shared_ptr<Mesh> ProcessMesh(const aiMesh* mesh, const aiScene* scene, size_t meshIndex);

private:
    std::shared_ptr<LoadedModel> currentModel = nullptr;
    std::vector<std::shared_ptr<LoadedModel>> loadedModels;

    std::string assimpVersion;
    std::string devilVersion;
};
