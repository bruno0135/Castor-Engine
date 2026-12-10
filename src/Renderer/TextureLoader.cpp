#include "TextureLoader.h"
#include "Resources/TextureImporter.h"
#include "Core/Globals.h"
#include <IL/il.h>
#include <IL/ilu.h>
#include <algorithm>
#include <filesystem>
#include <vector>

bool TextureLoader::initialized = false;
std::string TextureLoader::devilVersion = "Unknown";
std::shared_ptr<Texture> TextureLoader::checkerboardTexture = nullptr;

bool TextureLoader::InitDevIL() {
    if (initialized) {
        return true;
    }

    LOG("================ INITIALIZING DEVIL (IMAGE LIBRARY) ================");
    ilInit();
    iluInit();

    ILenum err = ilGetError();
    if (err != IL_NO_ERROR) {
        LOG("[DevIL Error] Failed to initialize DevIL: {}", reinterpret_cast<const char*>(iluErrorString(err)));
        devilVersion = "Error";
        return false;
    }

    // Configure coordinate origin for OpenGL (lower-left = 0,0)
    ilEnable(IL_ORIGIN_SET);
    ilOriginFunc(IL_ORIGIN_LOWER_LEFT);

    ILint ver = ilGetInteger(IL_VERSION_NUM);
    devilVersion = std::format("{}.{}.{}", ver / 100, (ver % 100) / 10, ver % 10);
    LOG("[DevIL] Developer's Image Library initialized (Version: {})", devilVersion);
    LOG("[DevIL] Origin orientation set to IL_ORIGIN_LOWER_LEFT (OpenGL standard)");
    LOG("=====================================================================");

    initialized = true;
    return true;
}

bool TextureLoader::Init() {
    if (!InitDevIL()) {
        return false;
    }

    // Pre-generate the procedural checkerboard texture so it is immediately available
    if (!checkerboardTexture || !checkerboardTexture->IsValid()) {
        CreateCheckerboardTexture(128, 128, 16);
    }
    return true;
}

void TextureLoader::CleanUp() {
    LOG("Shutting down DevIL and releasing cached textures...");
    checkerboardTexture.reset();
    if (initialized) {
        ilShutDown();
        initialized = false;
    }
}

std::shared_ptr<Texture> TextureLoader::LoadTexture(const std::string& filePath) {
    std::string extCheck = std::filesystem::path(filePath).extension().string();
    std::transform(extCheck.begin(), extCheck.end(), extCheck.begin(), ::tolower);
    if (extCheck == ".ctex") {
        return Castor::TextureImporter::Load(filePath);
    }

    if (!initialized) {
        if (!Init()) {
            return nullptr;
        }
    }

    if (!std::filesystem::exists(filePath)) {
        LOG("[DevIL Error] Texture file does not exist: '{}'", filePath);
        return nullptr;
    }

    LOG("[DevIL] Loading texture file: '{}'...", filePath);

    ILuint imageID = 0;
    ilGenImages(1, &imageID);
    ilBindImage(imageID);

    ILboolean loaded = ilLoadImage(filePath.c_str());
    if (!loaded) {
        ILenum err = ilGetError();
        LOG("[DevIL Error] Failed to load image '{}': {} (Error code: {})",
            filePath, reinterpret_cast<const char*>(iluErrorString(err)), err);
        ilDeleteImages(1, &imageID);
        return nullptr;
    }

    // Convert image to RGBA unsigned bytes for uniform OpenGL texture format
    if (!ilConvertImage(IL_RGBA, IL_UNSIGNED_BYTE)) {
        ILenum err = ilGetError();
        LOG("[DevIL Error] Failed to convert image '{}' to RGBA: {}",
            filePath, reinterpret_cast<const char*>(iluErrorString(err)));
        ilDeleteImages(1, &imageID);
        return nullptr;
    }

    ILint width = ilGetInteger(IL_IMAGE_WIDTH);
    ILint height = ilGetInteger(IL_IMAGE_HEIGHT);
    ILint bpp = ilGetInteger(IL_IMAGE_BYTES_PER_PIXEL);
    ILubyte* data = ilGetData();

    if (!data || width <= 0 || height <= 0) {
        LOG("[DevIL Error] Image '{}' has invalid pixel data or dimensions ({}x{})", filePath, width, height);
        ilDeleteImages(1, &imageID);
        return nullptr;
    }

    // Generate OpenGL 2D Texture
    GLuint textureID = 0;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);

    // Upload pixel data to GPU
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);

    // Bilinear magnification, Trilinear minification with mipmaps, repeat wrapping
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    glBindTexture(GL_TEXTURE_2D, 0);

    // Free CPU memory in DevIL
    ilDeleteImages(1, &imageID);

    std::filesystem::path p(filePath);
    std::string ext = p.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), ::toupper);

    LOG("[DevIL] Texture loaded successfully: '{}' [Resolution: {}x{} px, Channels: {}, Format: RGBA8 / {}, GL_ID: {}]",
        p.filename().string(), width, height, bpp, ext.empty() ? "UNKNOWN" : ext.substr(1), textureID);

    return std::make_shared<Texture>(textureID, width, height, bpp, filePath, "RGBA8");
}

std::shared_ptr<Texture> TextureLoader::CreateCheckerboardTexture(int width, int height, int checkSize) {
    if (width <= 0) width = 128;
    if (height <= 0) height = 128;
    if (checkSize <= 0) checkSize = 16;

    LOG("[TextureLoader] Generating procedural black-and-white checkerboard texture ({}x{}, cell: {}px)...",
        width, height, checkSize);

    // CPU buffer with alternating white and dark grey pixels
    std::vector<uint32_t> pixels(width * height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            bool isWhite = ((x / checkSize) + (y / checkSize)) % 2 == 0;
            // Little-endian RGBA: 0xAABBGGRR
            // White: (255, 255, 255, 255) -> 0xFFFFFFFF
            // Black/Dark Grey: (35, 35, 35, 255) -> 0xFF232323
            pixels[y * width + x] = isWhite ? 0xFFFFFFFF : 0xFF232323;
        }
    }

    // Generate OpenGL Texture
    GLuint textureID = 0;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);

    // Nearest filtering gives a crisp pixel-perfect checkerboard pattern
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    glBindTexture(GL_TEXTURE_2D, 0);

    LOG("[TextureLoader] Procedural Checkerboard texture ready on GPU (ID: {})", textureID);

    checkerboardTexture = std::make_shared<Texture>(textureID, width, height, 4, "Procedural::Checkerboard", "RGBA8");
    return checkerboardTexture;
}

std::shared_ptr<Texture> TextureLoader::GetCheckerboardTexture() {
    if (!checkerboardTexture || !checkerboardTexture->IsValid()) {
        CreateCheckerboardTexture(128, 128, 16);
    }
    return checkerboardTexture;
}
