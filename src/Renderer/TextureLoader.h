#pragma once

#include "Texture.h"
#include <memory>
#include <string>

class TextureLoader {
public:
    // Initialize DevIL and set OpenGL coordinate origin
    static bool Init();

    // Initialize DevIL library only (without requiring an active OpenGL context)
    static bool InitDevIL();

    // Clean up cached textures and shut down DevIL
    static void CleanUp();

    // Load an image file (PNG, DDS, TGA, JPG, BMP) via DevIL into an OpenGL texture
    static std::shared_ptr<Texture> LoadTexture(const std::string& filePath);

    // Generate procedural black-and-white checkerboard texture in CPU and upload to GPU
    static std::shared_ptr<Texture> CreateCheckerboardTexture(int width = 128, int height = 128, int checkSize = 16);

    // Get the shared reusable checkerboard texture
    static std::shared_ptr<Texture> GetCheckerboardTexture();

    // Retrieve DevIL version string
    static const std::string& GetDevILVersion() { return devilVersion; }

    static bool IsInitialized() { return initialized; }

private:
    static bool initialized;
    static std::string devilVersion;
    static std::shared_ptr<Texture> checkerboardTexture;
};
