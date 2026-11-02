#include "Modules/ModuleCamera.h"
#include "Core/Application.h"
#include "Scene/GameObject.h"
#include "Scene/ComponentTransform.h"
#include "Scene/ComponentMesh.h"
#include "Scene/ComponentTexture.h"
#include <iostream>
#include <cassert>
#include <cmath>
#include <string>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <functional>

static bool NearlyEqual(float a, float b, float eps = 0.001f) {
    return std::abs(a - b) <= eps;
}

static bool NearlyEqual(const glm::vec3& a, const glm::vec3& b, float eps = 0.001f) {
    return NearlyEqual(a.x, b.x, eps) && NearlyEqual(a.y, b.y, eps) && NearlyEqual(a.z, b.z, eps);
}

class TestCustomComponent : public Component {
public:
    TestCustomComponent(GameObject* owner) : Component(owner, ComponentType::Custom) {}
    bool Init() override { initCalled = true; return true; }
    void Update() override { updateCalled = true; }
    bool CleanUp() override { cleanUpCalled = true; return true; }

    bool initCalled = false;
    bool updateCalled = false;
    bool cleanUpCalled = false;
};

static int RunTests() {
    std::cout << "========================================" << std::endl;
    std::cout << " Running Castor Engine Unit Tests (2.2, 2.3, 2.4) " << std::endl;
    std::cout << "========================================" << std::endl;

    // Test 1: Component base lifecycle & owner reference
    {
        std::cout << "[TEST 1] Component base class..." << std::flush;
        auto go = std::make_unique<GameObject>("TestEntity");
        assert(go != nullptr);

        TestCustomComponent* comp = go->AddComponent<TestCustomComponent>();
        assert(comp != nullptr);
        assert(comp->GetOwner() == go.get());
        assert(comp->GetType() == ComponentType::Custom);
        assert(comp->initCalled == true);
        assert(comp->IsActive() == true);

        comp->Update();
        assert(comp->updateCalled == true);

        comp->SetActive(false);
        assert(comp->IsActive() == false);
        comp->SetActive(true);
        assert(comp->IsActive() == true);

        comp->CleanUp();
        assert(comp->cleanUpCalled == true);
        std::cout << " OK!" << std::endl;
    }

    // Test 2: ComponentTransform defaults, position, rotation, scale
    {
        std::cout << "[TEST 2] ComponentTransform vectors & matrices..." << std::flush;
        GameObject go("TransformEntity");
        ComponentTransform* t = go.GetTransform();
        assert(t != nullptr);
        assert(t->GetOwner() == &go);

        // Check defaults
        assert(NearlyEqual(t->GetPosition(), glm::vec3(0.0f, 0.0f, 0.0f)));
        assert(NearlyEqual(t->GetRotation(), glm::vec3(0.0f, 0.0f, 0.0f)));
        assert(NearlyEqual(t->GetScale(), glm::vec3(1.0f, 1.0f, 1.0f)));

        // Set Position, Rotation, Scale
        t->SetPosition(2.0f, 3.0f, 4.0f);
        t->SetRotation(10.0f, 20.0f, 30.0f);
        t->SetScale(0.5f, 1.5f, 2.5f);

        assert(NearlyEqual(t->GetPosition(), glm::vec3(2.0f, 3.0f, 4.0f)));
        assert(NearlyEqual(t->GetRotation(), glm::vec3(10.0f, 20.0f, 30.0f)));
        assert(NearlyEqual(t->GetScale(), glm::vec3(0.5f, 1.5f, 2.5f)));

        // Test local matrix
        glm::mat4 localMat = t->GetLocalMatrix();
        glm::vec3 localPos = glm::vec3(localMat[3]);
        assert(NearlyEqual(localPos, glm::vec3(2.0f, 3.0f, 4.0f)));

        // Test CalculateLocalMatrix matches GetLocalMatrix
        glm::mat4 calcLocalMat = t->CalculateLocalMatrix();
        for (int i = 0; i < 4; ++i) {
            for (int j = 0; j < 4; ++j) {
                assert(NearlyEqual(localMat[i][j], calcLocalMat[i][j]));
            }
        }

        // Test Translate and Rotate
        t->Translate(glm::vec3(1.0f, -1.0f, 2.0f));
        assert(NearlyEqual(t->GetPosition(), glm::vec3(3.0f, 2.0f, 6.0f)));
        t->Rotate(glm::vec3(5.0f, 0.0f, -10.0f));
        assert(NearlyEqual(t->GetRotation(), glm::vec3(15.0f, 20.0f, 20.0f)));

        // Test Reset
        t->Reset();
        assert(NearlyEqual(t->GetPosition(), glm::vec3(0.0f)));
        assert(NearlyEqual(t->GetRotation(), glm::vec3(0.0f)));
        assert(NearlyEqual(t->GetScale(), glm::vec3(1.0f)));

        std::cout << " OK!" << std::endl;
    }

    // Test 3: Recursive WorldMatrix calculation and dirty propagation in hierarchy
    {
        std::cout << "[TEST 3] Recursive worldMatrix & dirty propagation..." << std::flush;
        auto root = std::make_unique<GameObject>("Root");
        root->GetTransform()->SetPosition(10.0f, 0.0f, 0.0f);

        GameObject* child = root->CreateChild("Child");
        child->GetTransform()->SetPosition(0.0f, 5.0f, 0.0f);

        GameObject* grandchild = child->CreateChild("GrandChild");
        grandchild->GetTransform()->SetPosition(0.0f, 0.0f, 2.0f);

        // Root is at (10, 0, 0), Child is at (10, 5, 0), GrandChild is at (10, 5, 2)
        glm::vec3 rootGlobalPos = root->GetTransform()->GetGlobalPosition();
        glm::vec3 childGlobalPos = child->GetTransform()->GetGlobalPosition();
        glm::vec3 grandchildGlobalPos = grandchild->GetTransform()->GetGlobalPosition();

        assert(NearlyEqual(rootGlobalPos, glm::vec3(10.0f, 0.0f, 0.0f)));
        assert(NearlyEqual(childGlobalPos, glm::vec3(10.0f, 5.0f, 0.0f)));
        assert(NearlyEqual(grandchildGlobalPos, glm::vec3(10.0f, 5.0f, 2.0f)));

        // Test CalculateWorldMatrix matches GetWorldMatrix
        glm::mat4 directCalc = grandchild->GetTransform()->CalculateWorldMatrix();
        glm::mat4 cached = grandchild->GetTransform()->GetWorldMatrix();
        for (int i = 0; i < 4; ++i) {
            for (int j = 0; j < 4; ++j) {
                assert(NearlyEqual(directCalc[i][j], cached[i][j]));
            }
        }

        // Move Root: dirty flag must propagate down to grandchild automatically
        root->GetTransform()->SetPosition(25.0f, 1.0f, -4.0f);
        glm::vec3 updatedGrandchildPos = grandchild->GetTransform()->GetGlobalPosition();
        assert(NearlyEqual(updatedGrandchildPos, glm::vec3(25.0f, 6.0f, -2.0f)));

        // Scale propagation: scale root by 2
        root->GetTransform()->SetPosition(0.0f, 0.0f, 0.0f);
        root->GetTransform()->SetScale(2.0f, 2.0f, 2.0f);
        // Child local pos (0, 5, 0) becomes global (0, 10, 0)
        assert(NearlyEqual(child->GetTransform()->GetGlobalPosition(), glm::vec3(0.0f, 10.0f, 0.0f)));
        // Grandchild local pos (0, 0, 2) scaled by 2 becomes (0, 10, 4)
        assert(NearlyEqual(grandchild->GetTransform()->GetGlobalPosition(), glm::vec3(0.0f, 10.0f, 4.0f)));

        std::cout << " OK!" << std::endl;
    }

    // Test 4: Direction vectors and SetLocalMatrix decomposition
    {
        std::cout << "[TEST 4] Direction vectors & matrix decomposition..." << std::flush;
        GameObject go("DirEntity");
        ComponentTransform* t = go.GetTransform();

        // Standard OpenGL directions with identity transform:
        // Forward: -Z, Up: +Y, Right: +X
        assert(NearlyEqual(t->GetForward(), glm::vec3(0.0f, 0.0f, -1.0f)));
        assert(NearlyEqual(t->GetUp(), glm::vec3(0.0f, 1.0f, 0.0f)));
        assert(NearlyEqual(t->GetRight(), glm::vec3(1.0f, 0.0f, 0.0f)));

        // Set from arbitrary matrix
        glm::mat4 testMatrix = glm::translate(glm::mat4(1.0f), glm::vec3(7.0f, -3.0f, 12.0f));
        testMatrix = glm::scale(testMatrix, glm::vec3(3.0f, 3.0f, 3.0f));
        t->SetLocalMatrix(testMatrix);

        assert(NearlyEqual(t->GetPosition(), glm::vec3(7.0f, -3.0f, 12.0f)));
        assert(NearlyEqual(t->GetScale(), glm::vec3(3.0f, 3.0f, 3.0f)));
        std::cout << " OK!" << std::endl;
    }

    // Test 5: ComponentMesh OpenGL buffers, vertex & triangle counts, and Draw()
    {
        std::cout << "[TEST 5] ComponentMesh buffers, vertex/triangle counts & Draw()..." << std::flush;
        GameObject go("MeshEntity");
        ComponentMesh* meshComp = go.AddComponent<ComponentMesh>();

        assert(meshComp != nullptr);
        assert(meshComp->GetOwner() == &go);
        assert(meshComp->GetType() == ComponentType::Mesh);
        assert(std::string(meshComp->GetTypeName()) == "Mesh");

        // Initial state
        assert(meshComp->GetVAO() == 0);
        assert(meshComp->GetVBO() == 0);
        assert(meshComp->GetEBO() == 0);
        assert(meshComp->GetNumVertices() == 0);
        assert(meshComp->GetNumIndices() == 0);
        assert(meshComp->GetNumFaces() == 0);
        assert(meshComp->GetNumTriangles() == 0);
        assert(meshComp->HasMesh() == false);

        // Assign OpenGL buffers directly
        const GLuint mockVAO = 10;
        const GLuint mockVBO = 20;
        const GLuint mockEBO = 30;
        const unsigned int vertCount = 24;
        const unsigned int indexCount = 36;
        const unsigned int faceCount = 12; // 36 / 3 triangles

        meshComp->SetBuffers(mockVAO, mockVBO, mockEBO, vertCount, indexCount, faceCount);

        assert(meshComp->GetVAO() == mockVAO);
        assert(meshComp->GetVBO() == mockVBO);
        assert(meshComp->GetEBO() == mockEBO);
        assert(meshComp->GetNumVertices() == vertCount);
        assert(meshComp->GetVertexCount() == vertCount);
        assert(meshComp->GetNumIndices() == indexCount);
        assert(meshComp->GetIndexCount() == indexCount);
        assert(meshComp->GetNumFaces() == faceCount);
        assert(meshComp->GetNumTriangles() == faceCount);
        assert(meshComp->GetFaceCount() == faceCount);
        assert(meshComp->HasMesh() == true);

        // Name and normal debug properties
        meshComp->SetMeshName("TestCube");
        assert(meshComp->GetMeshName() == "TestCube");
        assert(meshComp->showVertexNormals == false);
        assert(meshComp->showFaceNormals == false);

        // Draw safety check with inactive component (should early return without OpenGL error)
        meshComp->SetActive(false);
        meshComp->Draw();

        // CleanUp resets buffers and counts
        meshComp->CleanUp();
        assert(meshComp->GetVAO() == 0);
        assert(meshComp->GetVBO() == 0);
        assert(meshComp->GetEBO() == 0);
        assert(meshComp->GetNumVertices() == 0);
        assert(meshComp->GetNumFaces() == 0);
        assert(meshComp->HasMesh() == false);

        std::cout << " OK!" << std::endl;
    }

    // Test 6: ComponentTexture active texture ID, metadata & useCheckerboard toggle
    {
        std::cout << "[TEST 6] ComponentTexture ID, metadata & useCheckerboard toggle..." << std::flush;
        GameObject go("TextureEntity");
        ComponentTexture* texComp = go.AddComponent<ComponentTexture>();

        assert(texComp != nullptr);
        assert(texComp->GetOwner() == &go);
        assert(texComp->GetType() == ComponentType::Texture);
        assert(std::string(texComp->GetTypeName()) == "Texture");

        // Initial state
        assert(texComp->GetActiveTextureID() == 0);
        assert(texComp->GetWidth() == 0);
        assert(texComp->GetHeight() == 0);
        assert(texComp->GetPath().empty());
        assert(texComp->useCheckerboard == false);
        assert(texComp->HasTexture() == false);

        // Set texture data
        const GLuint mockTexID = 42;
        const int mockW = 512;
        const int mockH = 512;
        const std::string mockPath = "Assets/Baker_house.png";

        texComp->SetTextureData(mockTexID, mockW, mockH, mockPath);

        assert(texComp->GetActiveTextureID() == mockTexID);
        assert(texComp->GetTextureID() == mockTexID);
        assert(texComp->GetOriginalTextureID() == mockTexID);
        assert(texComp->GetWidth() == mockW);
        assert(texComp->GetHeight() == mockH);
        assert(texComp->GetOriginalWidth() == mockW);
        assert(texComp->GetOriginalHeight() == mockH);
        assert(texComp->GetPath() == mockPath);
        assert(texComp->HasTexture() == true);

        // Toggle to Checkerboard
        texComp->useCheckerboard = true;
        assert(texComp->IsUsingCheckerboard() == true);
        assert(texComp->HasTexture() == true);

        // When toggled to checkerboard, original metadata is preserved!
        assert(texComp->GetOriginalTextureID() == mockTexID);
        assert(texComp->GetOriginalWidth() == mockW);
        assert(texComp->GetOriginalHeight() == mockH);
        assert(texComp->GetPath() == mockPath);

        // Toggle back to real texture
        texComp->useCheckerboard = false;
        assert(texComp->IsUsingCheckerboard() == false);
        assert(texComp->GetActiveTextureID() == mockTexID);
        assert(texComp->GetWidth() == mockW);
        assert(texComp->GetHeight() == mockH);
        assert(texComp->GetPath() == mockPath);

        // Toggle method
        texComp->ToggleCheckerboard();
        assert(texComp->useCheckerboard == true);
        texComp->ToggleCheckerboard();
        assert(texComp->useCheckerboard == false);

        // CleanUp
        texComp->CleanUp();
        assert(texComp->GetActiveTextureID() == 0);
        assert(texComp->GetWidth() == 0);
        assert(texComp->GetHeight() == 0);
        assert(texComp->GetPath().empty());
        assert(texComp->useCheckerboard == false);

        std::cout << " OK!" << std::endl;
    }

    // Test 7: Camera Focus & Framing (Task 3.2)
    {
        std::cout << "[TEST 7] ModuleCamera Focus & Smooth Framing (Task 3.2)..." << std::flush;
        ModuleCamera cam;
        cam.Init();

        // Check initial state
        assert(NearlyEqual(cam.target, glm::vec3(0.0f, 1.0f, 0.0f)));
        assert(NearlyEqual(cam.distance, 7.0f));

        // Instant focus
        glm::vec3 newTarget(10.0f, 5.0f, -2.0f);
        cam.Focus(newTarget, 4.0f, false);
        assert(NearlyEqual(cam.target, newTarget));
        assert(NearlyEqual(cam.distance, 4.0f));
        assert(!cam.IsTransitioning());

        // Smooth focus initialization
        glm::vec3 smoothTarget(0.0f, 2.0f, 0.0f);
        cam.Focus(smoothTarget, 6.0f, true);
        assert(cam.IsTransitioning());

        std::cout << " OK!" << std::endl;
    }

    std::cout << "========================================" << std::endl;
    std::cout << " ALL UNIT TESTS PASSED SUCCESSFULLY!    " << std::endl;
    std::cout << "========================================" << std::endl;
    return 0;
}

int main(int argc, char* argv[]) {
    if (argc > 1 && std::string(argv[1]) == "--test") {
        return RunTests();
    }

    Application app;

    if (!app.Init()) {
        std::cerr << "Application failed to initialize!\n";
        return -1;
    }

    UpdateStatus status = UPDATE_CONTINUE;
    while (status == UPDATE_CONTINUE) {
        status = app.Update();
    }

    if (!app.CleanUp()) {
        std::cerr << "Application cleanup failed!\n";
        return -1;
    }

    return 0;
}