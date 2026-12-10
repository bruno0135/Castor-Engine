#include "Core/Application.h"
#include "Resources/MeshImporter.h"
#include "Resources/TextureImporter.h"
#include "Resources/ModelImporter.h"
#include "Renderer/TextureLoader.h"
#include <cassert>
#include <cmath>
#include <filesystem>
#include <iostream>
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

        // Test DDS export too if texture exists alongside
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

int main(int argc, char* argv[]) {
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--test-formats") {
            return RunCustomFormatTests();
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
