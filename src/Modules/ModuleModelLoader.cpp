#include "ModuleModelLoader.h"
#include "Core/Application.h"
#include "Modules/ModuleRender.h"
#include "Renderer/TextureLoader.h"
#include "Scene/GameObject.h"
#include "Scene/ComponentTransform.h"
#include "Scene/ComponentMesh.h"
#include "Scene/ComponentTexture.h"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <assimp/version.h>
#include <chrono>
#include <filesystem>

ModuleModelLoader::ModuleModelLoader() = default;

ModuleModelLoader::~ModuleModelLoader() {
    CleanUp();
}

bool ModuleModelLoader::Init() {
    LOG("================ INITIALIZING 3D & IMAGE LIBRARIES ================");

    // 1. Assimp Initialization & Version Logging
    assimpVersion = fmt::format("{}.{}.{}", aiGetVersionMajor(), aiGetVersionMinor(), aiGetVersionRevision());
    LOG("[Assimp] Open Asset Import Library initialized successfully (Version: {})", assimpVersion);

    // 2. DevIL Initialization via TextureLoader
    if (TextureLoader::Init()) {
        devilVersion = TextureLoader::GetDevILVersion();
    } else {
        devilVersion = "Error";
    }

    LOG("====================================================================");

    // Auto-load BakerHouse or fallback test model if available at startup
    const std::vector<std::string> defaultPaths = {
        "Assets/BakerHouse.fbx",
        "Assets/baker_house.fbx",
        "../../Assets/BakerHouse.fbx",
        "../../Assets/baker_house.fbx",
        "../Assets/BakerHouse.fbx",
        "../Assets/baker_house.fbx",
        "Resources/BakerHouse.fbx",
        "Resources/baker_house.fbx",
        "../../Resources/BakerHouse.fbx",
        "Assets/test_cube.obj",
        "../../Assets/test_cube.obj"
    };

    for (const auto& path : defaultPaths) {
        if (std::filesystem::exists(path)) {
            LOG("[Assimp] Auto-loading startup model: '{}'", path);
            LoadModel(path);
            break;
        }
    }

    return true;
}

bool ModuleModelLoader::LoadModel(const std::string& filePath) {
    auto startTime = std::chrono::high_resolution_clock::now();

    LOG("----------------------------------------------------------------");
    LOG("[Assimp] Importing 3D Model: '{}'...", filePath);

    if (!std::filesystem::exists(filePath)) {
        LOG("[Assimp Error] File does not exist: '{}'", filePath);
        return false;
    }

    Assimp::Importer importer;

    // Standard optimization and post-processing flags for real-time 3D rendering
    unsigned int flags = aiProcess_Triangulate |
                         aiProcess_GenSmoothNormals |
                         aiProcess_JoinIdenticalVertices |
                         aiProcess_SortByPType |
                         aiProcess_ImproveCacheLocality;
    if (flipUVs) {
        flags |= aiProcess_FlipUVs;
    }

    const aiScene* scene = importer.ReadFile(filePath, flags);

    if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode) {
        LOG("[Assimp Error] Failed to load model '{}': {}", filePath, importer.GetErrorString());
        return false;
    }

    auto model = std::make_shared<LoadedModel>();
    std::filesystem::path p(filePath);
    model->name = p.stem().string();
    model->filePath = filePath;
    model->directory = p.parent_path().string();

    LOG("[Assimp] File structure: {} meshes, {} materials, {} textures, {} animations",
        scene->mNumMeshes, scene->mNumMaterials, scene->mNumTextures, scene->mNumAnimations);

    // 1. Process all meshes in the scene
    model->meshes.resize(scene->mNumMeshes);
    for (unsigned int i = 0; i < scene->mNumMeshes; ++i) {
        model->meshes[i] = ProcessMesh(scene->mMeshes[i], scene, i);
        if (model->meshes[i]) {
            model->totalVertices += model->meshes[i]->GetVertexCount();
            model->totalIndices  += model->meshes[i]->GetIndexCount();
            model->totalFaces    += model->meshes[i]->GetFaceCount();
        }
    }

    // 2. Recursively process node hierarchy starting from root for metadata inspection
    LOG("[Assimp] Traversing scene node hierarchy...");
    ProcessNode(scene->mRootNode, scene, model->rootNode, *model, 0);

    // 3. Auto-detect and load diffuse texture for model if available
    std::shared_ptr<Texture> modelTexture = nullptr;

    // 3a. Check embedded / referenced material diffuse texture
    for (unsigned int m = 0; m < scene->mNumMaterials; ++m) {
        aiString texPath;
        if (scene->mMaterials[m]->GetTexture(aiTextureType_DIFFUSE, 0, &texPath) == AI_SUCCESS) {
            std::filesystem::path fullPath = std::filesystem::path(model->directory) / texPath.C_Str();
            if (std::filesystem::exists(fullPath)) {
                modelTexture = TextureLoader::LoadTexture(fullPath.string());
                if (modelTexture) {
                    LOG("[Assimp] Loaded diffuse texture from material: '{}'", fullPath.string());
                    break;
                }
            }
        }
    }

    // 3b. Fallback: Search directory for common matching texture names (e.g. Baker_house.png)
    if (!modelTexture) {
        const std::vector<std::string> candidates = {
            (std::filesystem::path(model->directory) / (model->name + ".png")).string(),
            (std::filesystem::path(model->directory) / (model->name + ".dds")).string(),
            (std::filesystem::path(model->directory) / (model->name + ".tga")).string(),
            (std::filesystem::path(model->directory) / "Baker_house.png").string(),
            (std::filesystem::path(model->directory) / "baker_house.png").string(),
            "Assets/Baker_house.png",
            "Assets/BakerHouse.png",
            "../../Assets/Baker_house.png",
            "../../Assets/BakerHouse.png",
            "../Assets/Baker_house.png",
            "../Assets/BakerHouse.png",
            "Resources/Baker_house.png",
            "../../Resources/Baker_house.png"
        };

        for (const auto& candidate : candidates) {
            if (std::filesystem::exists(candidate)) {
                modelTexture = TextureLoader::LoadTexture(candidate);
                if (modelTexture) {
                    LOG("[Assimp] Auto-associated texture file: '{}'", candidate);
                    break;
                }
            }
        }
    }

    model->diffuseTexture = modelTexture;

    if (App && App->render) {
        App->render->selectedPrimitive = PrimitiveType::ImportedModel;
        if (modelTexture) {
            App->render->activeTexture = modelTexture;
            App->render->textureMode = ModuleRender::TextureMode::DiffuseTexture;
            App->render->textureEnabled = true;
        }
    }

    // 4. Instantiate GameObject hierarchy in the Scene: one GameObject per imported mesh (Task 2.5)
    if (App && App->GetRootGameObject()) {
        GameObject* sceneRoot = App->GetRootGameObject();
        GameObject* modelGO = sceneRoot->CreateChild(model->name);
        model->modelGameObject = modelGO;

        for (size_t i = 0; i < model->meshes.size(); ++i) {
            const auto& mesh = model->meshes[i];
            if (!mesh) continue;

            std::string meshName = mesh->GetName().empty() ? fmt::format("Mesh_{}", i) : mesh->GetName();
            GameObject* meshGO = modelGO->CreateChild(meshName);

            // 3 componentes mínimos requeridos: Transform (creado por GameObject), Mesh, Texture
            meshGO->AddComponent<ComponentMesh>(mesh);
            meshGO->AddComponent<ComponentTexture>(model->diffuseTexture);
        }

        if (!App->GetSelectedGameObject()) {
            App->SetSelectedGameObject(modelGO);
        }
        LOG("[Scene] Instantiated GameObject hierarchy for '{}' ({} mesh GameObjects) under Scene root",
            model->name, model->meshes.size());
    }

    auto endTime = std::chrono::high_resolution_clock::now();
    double elapsedMs = std::chrono::duration<double, std::milli>(endTime - startTime).count();

    currentModel = model;
    loadedModels.push_back(model);

    LOG("[Assimp] Model '{}' loaded successfully in {:.2f} ms!", model->name, elapsedMs);
    LOG("  -> Meshes:   {}", model->meshes.size());
    LOG("  -> Vertices: {}", model->totalVertices);
    LOG("  -> Faces:    {}", model->totalFaces);
    LOG("  -> Indices:  {}", model->totalIndices);
    LOG("----------------------------------------------------------------");

    return true;
}

GameObject* ModuleModelLoader::BuildGameObjectHierarchy(const aiNode* node, const aiScene* scene, GameObject* parentGO,
                                                     const std::vector<std::shared_ptr<Mesh>>& meshes,
                                                     std::shared_ptr<Texture> texture) {
    if (!node || !parentGO) return nullptr;

    std::string nodeName = (node->mName.length > 0) ? node->mName.C_Str() : "Node";
    GameObject* go = parentGO->CreateChild(nodeName);

    // Convert Assimp matrix to GLM and set local matrix on ComponentTransform
    const aiMatrix4x4& t = node->mTransformation;
    glm::mat4 localMat(
        t.a1, t.b1, t.c1, t.d1,
        t.a2, t.b2, t.c2, t.d2,
        t.a3, t.b3, t.c3, t.d3,
        t.a4, t.b4, t.c4, t.d4
    );
    go->GetTransform()->SetLocalMatrix(localMat);

    // Attach minimum 3 components: Transform (created by GameObject), Mesh, Texture
    if (node->mNumMeshes == 1) {
        unsigned int meshIdx = node->mMeshes[0];
        if (meshIdx < meshes.size()) {
            go->AddComponent<ComponentMesh>(meshes[meshIdx]);
        } else {
            go->AddComponent<ComponentMesh>();
        }
        go->AddComponent<ComponentTexture>(texture);
    } else if (node->mNumMeshes > 1) {
        unsigned int mesh0Idx = node->mMeshes[0];
        if (mesh0Idx < meshes.size()) {
            go->AddComponent<ComponentMesh>(meshes[mesh0Idx]);
        } else {
            go->AddComponent<ComponentMesh>();
        }
        go->AddComponent<ComponentTexture>(texture);

        for (unsigned int m = 1; m < node->mNumMeshes; ++m) {
            unsigned int meshIdx = node->mMeshes[m];
            std::string subName = (meshIdx < meshes.size() && meshes[meshIdx]) ?
                                  meshes[meshIdx]->GetName() : (nodeName + "_SubMesh" + std::to_string(m));
            GameObject* subGO = go->CreateChild(subName);
            if (meshIdx < meshes.size()) {
                subGO->AddComponent<ComponentMesh>(meshes[meshIdx]);
            } else {
                subGO->AddComponent<ComponentMesh>();
            }
            subGO->AddComponent<ComponentTexture>(texture);
        }
    } else {
        // Grouping node with 0 meshes: still attaches ComponentMesh and ComponentTexture
        // to strictly satisfy "Cada GameObject tendrá que tener, como mínimo, 3 componentes"
        go->AddComponent<ComponentMesh>();
        go->AddComponent<ComponentTexture>(texture);
    }

    // Recursively process child nodes
    for (unsigned int c = 0; c < node->mNumChildren; ++c) {
        BuildGameObjectHierarchy(node->mChildren[c], scene, go, meshes, texture);
    }

    return go;
}

void ModuleModelLoader::ProcessNode(const aiNode* node, const aiScene* scene, ModelNode& outNode, LoadedModel& model, int depth) {
    if (!node) return;

    outNode.name = node->mName.C_Str();

    // Convert Assimp row-major matrix to GLM column-major matrix
    const aiMatrix4x4& t = node->mTransformation;
    outNode.transform = glm::mat4(
        t.a1, t.b1, t.c1, t.d1,
        t.a2, t.b2, t.c2, t.d2,
        t.a3, t.b3, t.c3, t.d3,
        t.a4, t.b4, t.c4, t.d4
    );

    std::string indent(depth * 2, ' ');
    LOG("{}  + Node: '{}' (Meshes: {}, Children: {})", indent, outNode.name, node->mNumMeshes, node->mNumChildren);

    // Store mesh indices associated with this node
    outNode.meshIndices.reserve(node->mNumMeshes);
    for (unsigned int i = 0; i < node->mNumMeshes; ++i) {
        outNode.meshIndices.push_back(node->mMeshes[i]);
    }

    // Recursively process child nodes
    outNode.children.resize(node->mNumChildren);
    for (unsigned int i = 0; i < node->mNumChildren; ++i) {
        ProcessNode(node->mChildren[i], scene, outNode.children[i], model, depth + 1);
    }
}

std::shared_ptr<Mesh> ModuleModelLoader::ProcessMesh(const aiMesh* mesh, const aiScene* scene, size_t meshIndex) {
    if (!mesh) return nullptr;

    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;

    vertices.reserve(mesh->mNumVertices);

    for (unsigned int i = 0; i < mesh->mNumVertices; ++i) {
        Vertex vertex;

        // Position
        vertex.position = glm::vec3(mesh->mVertices[i].x, mesh->mVertices[i].y, mesh->mVertices[i].z);

        // Normal
        if (mesh->HasNormals()) {
            vertex.normal = glm::vec3(mesh->mNormals[i].x, mesh->mNormals[i].y, mesh->mNormals[i].z);
        } else {
            vertex.normal = glm::vec3(0.0f, 1.0f, 0.0f);
        }

        // Texture coordinates (Channel 0)
        if (mesh->HasTextureCoords(0)) {
            vertex.texCoords = glm::vec2(mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y);
        } else {
            vertex.texCoords = glm::vec2(0.0f, 0.0f);
        }

        // Vertex color (Channel 0 if present, otherwise default to white)
        if (mesh->HasVertexColors(0)) {
            vertex.color = glm::vec3(mesh->mColors[0][i].r, mesh->mColors[0][i].g, mesh->mColors[0][i].b);
        } else {
            vertex.color = glm::vec3(1.0f, 1.0f, 1.0f);
        }

        vertices.push_back(vertex);
    }

    // Indices from faces
    for (unsigned int f = 0; f < mesh->mNumFaces; ++f) {
        const aiFace& face = mesh->mFaces[f];
        for (unsigned int j = 0; j < face.mNumIndices; ++j) {
            indices.push_back(face.mIndices[j]);
        }
    }

    auto createdMesh = std::make_shared<Mesh>(vertices, indices);
    std::string meshName = mesh->mName.length > 0 ? mesh->mName.C_Str() : fmt::format("Mesh_{}", meshIndex);
    createdMesh->SetName(meshName);

    LOG("    [Mesh #{}] '{}': {} vertices, {} faces, {} indices (Normals: {}, UVs: {})",
        meshIndex,
        meshName,
        mesh->mNumVertices,
        mesh->mNumFaces,
        indices.size(),
        mesh->HasNormals() ? "Yes" : "No",
        mesh->HasTextureCoords(0) ? "Yes" : "No");

    return createdMesh;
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
