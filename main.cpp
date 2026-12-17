#include "Core/Application.h"
#include "Modules/ModuleResources.h"
#include "Resources/MeshImporter.h"
#include "Resources/TextureImporter.h"
#include "Resources/ModelImporter.h"
#include "Resources/AssetMeta.h"
#include "Resources/UUID.h"
#include "Renderer/TextureLoader.h"
#include "Scene/GameObject.h"
#include "Scene/ComponentMesh.h"
#include "Scene/ComponentTexture.h"
#include "Scene/ComponentTransform.h"
#include "Scene/Octree.h"
#include "Renderer/PrimitiveLibrary.h"
#include "Renderer/Frustum.h"
#include <glm/gtc/matrix_transform.hpp>
#include <SDL3/SDL.h>
#include <glad/glad.h>
#include <cassert>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

static int RunCustomFormatTests() {
    std::cout << "=== Running Custom Binary Format Tests ===\n";

    std::filesystem::path testDir = std::filesystem::temp_directory_path() / "castor_format_test";
    std::error_code ec;
    std::filesystem::remove_all(testDir, ec);
    std::filesystem::create_directories(testDir, ec);

    // 1. Mesh binary round-trip (.cmesh)
    {
        std::vector<Vertex> verts = {
            Vertex({ -1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 1.0f, 0.5f, 0.25f }, { 0.0f, 0.0f }),
            Vertex({  1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.2f, 0.8f, 0.4f }, { 1.0f, 0.0f }),
            Vertex({  0.0f, 2.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { 0.9f, 0.1f, 0.7f }, { 0.5f, 1.0f })
        };
        std::vector<unsigned int> indices = { 0, 1, 2 };
        std::string meshPath = (testDir / "tri.cmesh").string();

        if (!Castor::MeshImporter::Save(verts, indices, "TestTriangle", meshPath)) {
            std::cerr << "[FAIL] MeshImporter::Save failed\n";
            return 1;
        }
        if (!Castor::MeshImporter::IsValid(meshPath)) {
            std::cerr << "[FAIL] MeshImporter::IsValid failed\n";
            return 1;
        }

        std::vector<Vertex> loadedVerts;
        std::vector<unsigned int> loadedIndices;
        std::string loadedName;
        AABB loadedAABB;
        if (!Castor::MeshImporter::LoadRaw(meshPath, loadedVerts, loadedIndices, loadedName, loadedAABB)) {
            std::cerr << "[FAIL] MeshImporter::LoadRaw failed\n";
            return 1;
        }

        if (loadedName != "TestTriangle" || loadedVerts.size() != 3 || loadedIndices != indices) {
            std::cerr << "[FAIL] Mesh metadata/indices mismatch\n";
            return 1;
        }
        for (size_t i = 0; i < verts.size(); ++i) {
            if (glm::length(loadedVerts[i].position - verts[i].position) > 1e-6f ||
                glm::length(loadedVerts[i].normal - verts[i].normal) > 1e-6f ||
                glm::length(loadedVerts[i].color - verts[i].color) > 1e-6f ||
                glm::length(loadedVerts[i].texCoords - verts[i].texCoords) > 1e-6f) {
                std::cerr << "[FAIL] Vertex mismatch at index " << i << "\n";
                return 1;
            }
        }
        std::cout << "[PASS] MeshImporter (.cmesh) round-trip OK\n";
    }

    // 2. Texture binary round-trip (.ctex)
    {
        const int w = 4, h = 4, bpp = 4;
        std::vector<uint8_t> pixels(w * h * bpp);
        for (size_t i = 0; i < pixels.size(); ++i) {
            pixels[i] = static_cast<uint8_t>((i * 37) % 256);
        }
        Castor::TextureImportOptions opts;
        opts.generateMipmaps = true;
        opts.flipVertical = true;
        opts.linearFilter = false;
        opts.repeatWrap = false;

        std::string texPath = (testDir / "raw.ctex").string();
        if (!Castor::TextureImporter::SaveRaw(w, h, bpp, pixels.data(), static_cast<uint32_t>(pixels.size()), texPath, opts)) {
            std::cerr << "[FAIL] TextureImporter::SaveRaw failed\n";
            return 1;
        }
        if (!Castor::TextureImporter::IsValid(texPath)) {
            std::cerr << "[FAIL] TextureImporter::IsValid failed\n";
            return 1;
        }

        int rw = 0, rh = 0, rbpp = 0;
        std::vector<uint8_t> rpixels;
        Castor::TextureImportOptions ropts;
        if (!Castor::TextureImporter::LoadRaw(texPath, rw, rh, rbpp, rpixels, ropts)) {
            std::cerr << "[FAIL] TextureImporter::LoadRaw failed\n";
            return 1;
        }

        if (rw != w || rh != h || rbpp != bpp || rpixels != pixels ||
            ropts.generateMipmaps != opts.generateMipmaps ||
            ropts.flipVertical != opts.flipVertical ||
            ropts.linearFilter != opts.linearFilter ||
            ropts.repeatWrap != opts.repeatWrap) {
            std::cerr << "[FAIL] Texture raw round-trip mismatch\n";
            return 1;
        }
        std::cout << "[PASS] TextureImporter (.ctex) raw round-trip OK\n";
    }

    // 3. Real Asset export (BakerHouse.fbx -> .cmodel + .cmesh + .ctex, plus DDS check)
    std::string bakerFbx = "Assets/BakerHouse.fbx";
    if (!std::filesystem::exists(bakerFbx)) {
        bakerFbx = "../../Assets/BakerHouse.fbx";
    }
    if (std::filesystem::exists(bakerFbx)) {
        Castor::ModelExportInfo info;
        std::string exportDir = (testDir / "BakerExport").string();
        if (!Castor::ModelImporter::ExportFromAssimp(bakerFbx, exportDir, false, &info)) {
            std::cerr << "[FAIL] ModelImporter::ExportFromAssimp failed on " << bakerFbx << "\n";
            return 1;
        }
        if (!Castor::ModelImporter::IsValid(info.modelFilePath) || info.meshFilePaths.empty()) {
            std::cerr << "[FAIL] Exported .cmodel invalid or missing meshes\n";
            return 1;
        }
        for (const auto& mp : info.meshFilePaths) {
            if (!Castor::MeshImporter::IsValid(mp)) {
                std::cerr << "[FAIL] Invalid exported .cmesh: " << mp << "\n";
                return 1;
            }
        }
        if (!info.textureFilePath.empty() && !Castor::TextureImporter::IsValid(info.textureFilePath)) {
            std::cerr << "[FAIL] Invalid exported .ctex: " << info.textureFilePath << "\n";
            return 1;
        }
        std::cout << "[PASS] BakerHouse export (.cmodel + " << info.meshFilePaths.size() << " .cmesh + .ctex) OK\n";

        std::filesystem::path pngPath = std::filesystem::path(bakerFbx).parent_path() / "Baker_house.png";
        if (std::filesystem::exists(pngPath)) {
            std::string ddsOut = (testDir / "Baker_house.dds").string();
            if (!Castor::TextureImporter::ExportToDDS(pngPath.string(), ddsOut) || !std::filesystem::exists(ddsOut)) {
                std::cerr << "[FAIL] TextureImporter::ExportToDDS failed\n";
                return 1;
            }
            std::cout << "[PASS] TextureImporter::ExportToDDS (.dds) OK\n";
        }
    } else {
        std::cout << "[WARN] Assets/BakerHouse.fbx not found from cwd, skipping real asset export check.\n";
    }

    TextureLoader::CleanUp();
    std::filesystem::remove_all(testDir, ec);
    std::cout << "=== All Custom Binary Format Tests PASSED ===\n";
    return 0;
}

static int RunResourceManagerTests() {
    std::cout << "=== Running Resource Manager & Reference Counting Tests ===\n";

    // 1. UUID generation & hex conversion check
    Castor::UID id1 = Castor::UUID::Generate();
    Castor::UID id2 = Castor::UUID::Generate();
    if (id1 == Castor::INVALID_UID || id2 == Castor::INVALID_UID || id1 == id2) {
        std::cerr << "[FAIL] UUID generation failed\n";
        return 1;
    }
    if (Castor::UUID::FromHexString(Castor::UUID::ToHexString(id1)) != id1) {
        std::cerr << "[FAIL] UUID hex round-trip failed\n";
        return 1;
    }
    std::cout << "[PASS] UUID generation & hex conversion OK\n";

    // Initialize hidden SDL3 + OpenGL context for real Mesh/Texture GPU verification
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "[FAIL] SDL_Init failed: " << SDL_GetError() << "\n";
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_Window* hiddenWin = SDL_CreateWindow("ResourceTest", 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    if (!hiddenWin) {
        std::cerr << "[FAIL] SDL_CreateWindow failed\n";
        SDL_Quit();
        return 1;
    }
    SDL_GLContext glCtx = SDL_GL_CreateContext(hiddenWin);
    if (!glCtx || !gladLoadGLLoader((GLADloadproc)SDL_GL_GetProcAddress)) {
        std::cerr << "[FAIL] OpenGL/GLAD init failed\n";
        if (glCtx) SDL_GL_DestroyContext(glCtx);
        SDL_DestroyWindow(hiddenWin);
        SDL_Quit();
        return 1;
    }

    std::filesystem::path testDir = std::filesystem::temp_directory_path() / "castor_res_test";
    std::error_code ec;
    std::filesystem::remove_all(testDir, ec);
    std::filesystem::create_directories(testDir, ec);

    // Prepare sample .ctex on disk
    std::vector<uint8_t> pixels(4 * 4 * 4, 255);
    std::string ctexPath = (testDir / "shared_tex.ctex").string();
    if (!Castor::TextureImporter::SaveRaw(4, 4, 4, pixels.data(), static_cast<uint32_t>(pixels.size()), ctexPath)) {
        std::cerr << "[FAIL] Failed writing test .ctex\n";
        return 1;
    }

    // Minimal Application-less ModuleResources wiring via lightweight local Application-compatible App->resources
    struct TestHarness {
        ModuleResources resources;
        Application* prevApp = nullptr;
    };

    // Instantiate a real Application object? Wait: Application::Init creates full window/editor.
    // Instead, allocate a minimal Application-like global or test ModuleResources directly + verify App==nullptr safe path AND full path!
    std::filesystem::create_directories(testDir / "EmptyAssets", ec);
    ModuleResources resMgr;
    resMgr.SetRootDirectories((testDir / "EmptyAssets").string(), (testDir / "EmptyLibrary").string());
    resMgr.Init();

    // Test deduplication: loading same texture path twice yields same UID & single resource in memory
    auto texResA = resMgr.GetOrLoadTexture(ctexPath);
    auto texResB = resMgr.GetOrLoadTexture((testDir / "." / "shared_tex.ctex").string());
    if (!texResA || !texResB || texResA.get() != texResB.get() || texResA->GetUID() != texResB->GetUID()) {
        std::cerr << "[FAIL] Texture deduplication by path/UUID failed\n";
        return 1;
    }
    if (resMgr.GetTotalResourceCount() != 1) {
        std::cerr << "[FAIL] Expected 1 texture resource in registry, got " << resMgr.GetTotalResourceCount() << "\n";
        return 1;
    }
    std::cout << "[PASS] Texture deduplication OK (same UID & single GPU resource)\n";

    auto meshResA = resMgr.GetOrCreateProceduralMesh(Castor::ProceduralPrimitiveKind::CubeIndexed);
    auto meshResB = resMgr.GetOrCreateProceduralMesh(Castor::ProceduralPrimitiveKind::CubeIndexed);
    if (!meshResA || !meshResB || meshResA.get() != meshResB.get() || meshResA->GetUID() != meshResB->GetUID()) {
        std::cerr << "[FAIL] Mesh deduplication failed\n";
        return 1;
    }
    if (resMgr.GetTotalResourceCount() != 2) {
        std::cerr << "[FAIL] Expected 2 resources in registry, got " << resMgr.GetTotalResourceCount() << "\n";
        return 1;
    }
    std::cout << "[PASS] Mesh deduplication OK (same UID & single VAO)\n";

    // Attach to 10 GameObjects (simulating 10 GameObjects sharing the exact same mesh & texture)
    {
        auto root = std::make_unique<GameObject>("TestRoot");
        std::vector<GameObject*> objects;
        for (int i = 0; i < 10; ++i) {
            GameObject* go = root->CreateChild("SharedObj_" + std::to_string(i));
            go->AddComponent<ComponentMesh>(meshResA);
            go->AddComponent<ComponentTexture>(texResA);
            objects.push_back(go);
        }

        if (meshResA->GetReferenceCount() != 10 || texResA->GetReferenceCount() != 10) {
            std::cerr << "[FAIL] Expected 10 references on mesh and texture, got mesh="
                      << meshResA->GetReferenceCount() << " tex=" << texResA->GetReferenceCount() << "\n";
            return 1;
        }
        if (resMgr.GetTotalResourceCount() != 2 || resMgr.GetLoadedResourceCount() != 2) {
            std::cerr << "[FAIL] Expected 2 loaded resources in memory for 10 GameObjects\n";
            return 1;
        }
        std::cout << "[PASS] 10 GameObjects share 1 Mesh (Refs=10) & 1 Texture (Refs=10) in memory OK\n";

        // Delete 4 GameObjects -> Refs must drop to 6
        for (int i = 0; i < 4; ++i) {
            root->DeleteChild(objects[i]);
        }
        if (meshResA->GetReferenceCount() != 6 || texResA->GetReferenceCount() != 6) {
            std::cerr << "[FAIL] Expected 6 references after deleting 4 objects\n";
            return 1;
        }
        std::cout << "[PASS] Partial release OK (Refs=6 after deleting 4/10 GameObjects)\n";
    }
    // Note: when ComponentTexture/ComponentMesh run with App==nullptr, CleanUp() decremented refCount directly;
    // verify refCount reached 0 and explicitly test ReleaseResource unloading:
    if (meshResA->GetReferenceCount() != 0 || texResA->GetReferenceCount() != 0) {
        std::cerr << "[FAIL] Expected 0 references after destroying all 10 GameObjects, got mesh="
                  << meshResA->GetReferenceCount() << " tex=" << texResA->GetReferenceCount() << "\n";
        return 1;
    }
    resMgr.UnloadUnusedResources();
    if (meshResA->IsLoadedInMemory() || texResA->IsLoadedInMemory()) {
        std::cerr << "[FAIL] Expected unused resources to be unloaded from memory at 0 refs\n";
        return 1;
    }
    std::cout << "[PASS] Zero references -> unloaded from GPU memory OK\n";

    // Test AcquireResource reloading back into memory from 0 -> 1 -> 0 via ModuleResources directly
    auto reacquiredMesh = resMgr.AcquireMesh(meshResA->GetUID());
    auto reacquiredTex  = resMgr.AcquireTexture(texResA->GetUID());
    if (!reacquiredMesh || !reacquiredMesh->IsLoadedInMemory() || reacquiredMesh->GetReferenceCount() != 1 ||
        !reacquiredTex  || !reacquiredTex->IsLoadedInMemory()  || reacquiredTex->GetReferenceCount() != 1) {
        std::cerr << "[FAIL] Re-acquire from 0 -> 1 failed\n";
        return 1;
    }
    resMgr.ReleaseResource(meshResA->GetUID());
    resMgr.ReleaseResource(texResA->GetUID());
    if (meshResA->GetReferenceCount() != 0 || meshResA->IsLoadedInMemory() ||
        texResA->GetReferenceCount() != 0  || texResA->IsLoadedInMemory()) {
        std::cerr << "[FAIL] ReleaseResource 1 -> 0 unload failed\n";
        return 1;
    }
    std::cout << "[PASS] AcquireResource (0->1) & ReleaseResource (1->0 auto-unload) OK\n";

    resMgr.CleanUp();
    TextureLoader::CleanUp();
    std::filesystem::remove_all(testDir, ec);
    SDL_GL_DestroyContext(glCtx);
    SDL_DestroyWindow(hiddenWin);
    SDL_Quit();

    std::cout << "=== All Resource Manager Tests PASSED ===\n";
    return 0;
}

static int RunMetaAndLibraryTests() {
    std::cout << "=== Running .meta & /Library Regeneration Tests ===\n";

    std::string bakerFbx = "Assets/BakerHouse.fbx";
    std::string bakerPng = "Assets/Baker_house.png";
    if (!std::filesystem::exists(bakerFbx)) {
        bakerFbx = "../../Assets/BakerHouse.fbx";
        bakerPng = "../../Assets/Baker_house.png";
    }
    if (!std::filesystem::exists(bakerFbx) || !std::filesystem::exists(bakerPng)) {
        std::cerr << "[FAIL] BakerHouse.fbx or Baker_house.png not found for .meta test\n";
        return 1;
    }

    std::filesystem::path testRoot = std::filesystem::temp_directory_path() / "castor_meta_test";
    std::filesystem::path assetsDir = testRoot / "Assets";
    std::filesystem::path libraryDir = testRoot / "Library";
    std::error_code ec;
    std::filesystem::remove_all(testRoot, ec);
    std::filesystem::create_directories(assetsDir, ec);

    std::filesystem::copy_file(bakerFbx, assetsDir / "BakerHouse.fbx", std::filesystem::copy_options::overwrite_existing);
    std::filesystem::copy_file(bakerPng, assetsDir / "Baker_house.png", std::filesystem::copy_options::overwrite_existing);

    ModuleResources resMgr;
    resMgr.SetRootDirectories(assetsDir.string(), libraryDir.string());

    // 1. Initial scan: should detect 2 new assets, create 2 .meta files, compile 2 assets into /Library
    AssetSyncReport r1 = resMgr.SyncAssets();
    if (r1.scannedFiles != 2 || r1.newMetasCreated != 2 || r1.compiledAssets != 2 || r1.failedAssets != 0) {
        std::cerr << "[FAIL] Initial SyncAssets mismatch (scanned=" << r1.scannedFiles
                  << ", newMeta=" << r1.newMetasCreated
                  << ", compiled=" << r1.compiledAssets
                  << ", failed=" << r1.failedAssets << ")\n";
        return 1;
    }

    std::string pngMetaPath = (assetsDir / "Baker_house.png.meta").string();
    std::string fbxMetaPath = (assetsDir / "BakerHouse.fbx.meta").string();
    if (!std::filesystem::exists(pngMetaPath) || !std::filesystem::exists(fbxMetaPath)) {
        std::cerr << "[FAIL] Expected .meta files were not created\n";
        return 1;
    }

    Castor::AssetMeta pngMeta, fbxMeta;
    if (!Castor::AssetMetaSerializer::Load(pngMetaPath, pngMeta) ||
        !Castor::AssetMetaSerializer::Load(fbxMetaPath, fbxMeta)) {
        std::cerr << "[FAIL] Failed parsing generated .meta files\n";
        return 1;
    }
    if (!std::filesystem::exists(pngMeta.libraryFile) ||
        !std::filesystem::exists(fbxMeta.libraryFile) ||
        fbxMeta.subMeshes.size() != 2) {
        std::cerr << "[FAIL] Compiled /Library binaries missing after initial sync\n";
        return 1;
    }
    for (const auto& sm : fbxMeta.subMeshes) {
        if (!std::filesystem::exists(sm.libraryFile)) {
            std::cerr << "[FAIL] Missing subMesh binary: " << sm.libraryFile << "\n";
            return 1;
        }
    }
    std::cout << "[PASS] Initial /Assets scan created .meta files and compiled /Library OK\n";

    // 2. Second scan without changes: 0 new .meta, 0 compiled, 2 up-to-date
    AssetSyncReport r2 = resMgr.SyncAssets();
    if (r2.newMetasCreated != 0 || r2.compiledAssets != 0 || r2.upToDateAssets != 2) {
        std::cerr << "[FAIL] Incremental cache hit check failed (compiled=" << r2.compiledAssets
                  << ", upToDate=" << r2.upToDateAssets << ")\n";
        return 1;
    }
    std::cout << "[PASS] Incremental SyncAssets skipped up-to-date assets OK\n";

    // 3. Delete entire /Library folder and regenerate 100% preserving exact UUIDs
    std::filesystem::remove_all(libraryDir, ec);
    if (std::filesystem::exists(libraryDir)) {
        std::cerr << "[FAIL] Failed deleting /Library for regeneration test\n";
        return 1;
    }

    AssetSyncReport r3 = resMgr.SyncAssets();
    if (r3.newMetasCreated != 0 || r3.compiledAssets != 2 || r3.failedAssets != 0) {
        std::cerr << "[FAIL] Library regeneration after deletion failed (compiled=" << r3.compiledAssets
                  << ", failed=" << r3.failedAssets << ")\n";
        return 1;
    }

    Castor::AssetMeta pngMetaAfter, fbxMetaAfter;
    Castor::AssetMetaSerializer::Load(pngMetaPath, pngMetaAfter);
    Castor::AssetMetaSerializer::Load(fbxMetaPath, fbxMetaAfter);
    if (pngMetaAfter.uid != pngMeta.uid || fbxMetaAfter.uid != fbxMeta.uid ||
        fbxMetaAfter.subMeshes.size() != fbxMeta.subMeshes.size() ||
        fbxMetaAfter.subMeshes[0].uid != fbxMeta.subMeshes[0].uid ||
        fbxMetaAfter.subMeshes[1].uid != fbxMeta.subMeshes[1].uid) {
        std::cerr << "[FAIL] UUIDs changed during /Library regeneration!\n";
        return 1;
    }
    if (!std::filesystem::exists(pngMetaAfter.libraryFile) ||
        !std::filesystem::exists(fbxMetaAfter.libraryFile) ||
        !std::filesystem::exists(fbxMetaAfter.subMeshes[0].libraryFile) ||
        !std::filesystem::exists(fbxMetaAfter.subMeshes[1].libraryFile)) {
        std::cerr << "[FAIL] Regenerated /Library files missing!\n";
        return 1;
    }
    std::cout << "[PASS] Full /Library deletion & 100% regeneration with identical UUIDs OK\n";

    // 4. Modify import options in .meta and reimport
    pngMetaAfter.textureOptions.flipVertical = true;
    pngMetaAfter.textureOptions.generateMipmaps = false;
    if (!resMgr.UpdateAssetMeta(pngMetaAfter, true)) {
        std::cerr << "[FAIL] UpdateAssetMeta + Reimport failed\n";
        return 1;
    }

    int tw = 0, th = 0, tbpp = 0;
    std::vector<uint8_t> tpixels;
    Castor::TextureImportOptions topts;
    if (!Castor::TextureImporter::LoadRaw(pngMetaAfter.libraryFile, tw, th, tbpp, tpixels, topts) ||
        !topts.flipVertical || topts.generateMipmaps) {
        std::cerr << "[FAIL] Reimported .ctex did not reflect updated .meta options\n";
        return 1;
    }
    std::cout << "[PASS] .meta import options persisted and applied on Reimport OK\n";

    // 5. Delete asset from /Assets and verify its .meta and ALL /Library binaries are destroyed
    std::string bakerAssetPath = (assetsDir / "BakerHouse.fbx").lexically_normal().generic_string();
    std::string deletedCmodel = fbxMetaAfter.libraryFile;
    std::string deletedCmesh0 = fbxMetaAfter.subMeshes[0].libraryFile;
    std::string deletedCmesh1 = fbxMetaAfter.subMeshes[1].libraryFile;
    if (!resMgr.DeleteAssetAndLibrary(bakerAssetPath)) {
        std::cerr << "[FAIL] DeleteAssetAndLibrary returned false\n";
        return 1;
    }
    if (std::filesystem::exists(bakerAssetPath) ||
        std::filesystem::exists(fbxMetaPath) ||
        std::filesystem::exists(deletedCmodel) ||
        std::filesystem::exists(deletedCmesh0) ||
        std::filesystem::exists(deletedCmesh1)) {
        std::cerr << "[FAIL] Asset, .meta, or /Library binary survived DeleteAssetAndLibrary!\n";
        return 1;
    }
    std::cout << "[PASS] DeleteAssetAndLibrary removed /Assets file, .meta, and /Library binaries OK\n";

    resMgr.CleanUp();
    TextureLoader::CleanUp();
    std::filesystem::remove_all(testRoot, ec);
    std::cout << "=== All .meta & /Library Tests PASSED ===\n";
    return 0;
}

static int RunOctreeAndStaticTests() {
    std::cout << "=== Running Octree & Static GameObject Tests ===\n";

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "[FAIL] SDL_Init failed: " << SDL_GetError() << "\n";
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_Window* hiddenWin = SDL_CreateWindow("OctreeTest", 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    if (!hiddenWin) {
        std::cerr << "[FAIL] SDL_CreateWindow failed\n";
        SDL_Quit();
        return 1;
    }
    SDL_GLContext glCtx = SDL_GL_CreateContext(hiddenWin);
    if (!glCtx || !gladLoadGLLoader((GLADloadproc)SDL_GL_GetProcAddress)) {
        std::cerr << "[FAIL] OpenGL/GLAD init failed\n";
        if (glCtx) SDL_GL_DestroyContext(glCtx);
        SDL_DestroyWindow(hiddenWin);
        SDL_Quit();
        return 1;
    }

    auto cubeMesh = PrimitiveLibrary::CreateCubeIndexed(1.0f);
    auto root = std::make_unique<GameObject>("TestRoot");

    std::vector<GameObject*> staticBoxes;
    for (int i = 0; i < 16; ++i) {
        GameObject* box = root->CreateChild("StaticBox_" + std::to_string(i));
        float y = (i < 8) ? -4.0f : 4.0f;
        box->GetTransform()->SetPosition(static_cast<float>((i % 4) * 6 - 9), y, static_cast<float>(((i / 4) % 2) * 8 - 4));
        box->AddComponent<ComponentMesh>(cubeMesh);
        box->SetStatic(true);
        staticBoxes.push_back(box);
    }

    GameObject* dynamicBox = root->CreateChild("DynamicBox");
    dynamicBox->GetTransform()->SetPosition(3.0f, 0.0f, 3.0f);
    dynamicBox->AddComponent<ComponentMesh>(cubeMesh);

    // Build Octree with only static boxes (matching ModuleScene behavior)
    Octree octree(AABB(glm::vec3(-20.0f), glm::vec3(20.0f)), 2, 5);
    octree.Build(staticBoxes);

    if (octree.GetObjectCount() != 16 || octree.GetNodeCount() <= 1 || octree.Contains(dynamicBox)) {
        std::cerr << "[FAIL] Octree build/containment mismatch (objs=" << octree.GetObjectCount()
                  << ", nodes=" << octree.GetNodeCount() << ")\n";
        return 1;
    }
    std::cout << "[PASS] Octree subdivided (" << octree.GetNodeCount() << " nodes) with 16 static objects OK\n";

    // Iterative Ray query + OctreeQueryStats (aimed at x = -9, y = -4, z = -4 row)
    Ray ray(glm::vec3(-9.0f, -4.0f, 20.0f), glm::vec3(0.0f, 0.0f, -1.0f));
    std::vector<GameObject*> rayHits;
    OctreeQueryStats rayStats;
    octree.QueryRay(ray, rayHits, &rayStats);
    if (rayHits.empty() || rayStats.nodeTests == 0 || rayStats.objectTests >= 16) {
        std::cerr << "[FAIL] Iterative QueryRay pruning failed (hits=" << rayHits.size()
                  << ", nodeTests=" << rayStats.nodeTests
                  << ", objTests=" << rayStats.objectTests << ")\n";
        return 1;
    }
    std::cout << "[PASS] Iterative QueryRay pruned branches (hits=" << rayHits.size()
              << ", nodeTests=" << rayStats.nodeTests << ", objTests=" << rayStats.objectTests << ") OK\n";

    // BoundingSphere & templated CollectIntersections query
    std::vector<GameObject*> sphereHits;
    OctreeQueryStats sphereStats;
    octree.QueryIntersections(sphereHits, BoundingSphere(glm::vec3(-9.0f, -4.0f, -4.0f), 1.5f), &sphereStats);
    if (sphereHits.size() != 1 || sphereHits[0] != staticBoxes[0]) {
        std::cerr << "[FAIL] BoundingSphere intersection query mismatch (hits=" << sphereHits.size() << ")\n";
        return 1;
    }
    std::cout << "[PASS] Template QueryIntersections(BoundingSphere) OK\n";

    // Frustum culling query (looking along -Z at x=-9, y=-4)
    glm::mat4 view = glm::lookAt(glm::vec3(-9.0f, -4.0f, 5.0f), glm::vec3(-9.0f, -4.0f, -4.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    glm::mat4 proj = glm::perspective(glm::radians(45.0f), 1.0f, 0.5f, 30.0f);
    Frustum frustum(proj * view);
    std::vector<GameObject*> frustumHits;
    OctreeQueryStats frustumStats;
    octree.QueryFrustum(frustum, frustumHits, &frustumStats);
    if (frustumHits.empty() || frustumHits.size() >= 16) {
        std::cerr << "[FAIL] QueryFrustum culling mismatch (visible=" << frustumHits.size() << ")\n";
        return 1;
    }
    std::cout << "[PASS] Iterative QueryFrustum culled off-screen static objects (visible="
              << frustumHits.size() << "/16, tests=" << frustumStats.GetTotalTests() << ") OK\n";

    // Parenting static hierarchy helpers
    GameObject* parent = root->CreateChild("StaticParent");
    GameObject* child = parent->CreateChild("Child");
    parent->SetStatic(true, true);
    if (!parent->IsStatic() || !child->IsStatic() || !child->IsStaticInHierarchy() || !parent->HasStaticDescendant()) {
        std::cerr << "[FAIL] Static hierarchy propagation failed\n";
        return 1;
    }
    std::cout << "[PASS] Static hierarchy propagation & queries OK\n";

    cubeMesh.reset();
    root.reset();
    SDL_GL_DestroyContext(glCtx);
    SDL_DestroyWindow(hiddenWin);
    SDL_Quit();

    std::cout << "=== All Octree & Static GameObject Tests PASSED ===\n";
    return 0;
}

int main(int argc, char* argv[]) {
    for (int i = 1; i < argc; ++i) {
        std::string arg(argv[i]);
        if (arg == "--test-formats") {
            return RunCustomFormatTests();
        }
        if (arg == "--test-resources") {
            return RunResourceManagerTests();
        }
        if (arg == "--test-meta") {
            return RunMetaAndLibraryTests();
        }
        if (arg == "--test-octree") {
            return RunOctreeAndStaticTests();
        }
    }

    // Si el motor se lanza desde otra carpeta (acceso directo, terminal...), usar /Assets junto al ejecutable
    std::error_code cwdError;
    if (!std::filesystem::exists("Assets", cwdError)) {
        if (const char* basePath = SDL_GetBasePath()) {
            if (std::filesystem::exists(std::filesystem::path(basePath) / "Assets", cwdError)) {
                std::filesystem::current_path(basePath, cwdError);
            }
        }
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
