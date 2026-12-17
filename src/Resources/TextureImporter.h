#pragma once

#include "Renderer/Texture.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace Castor {

    struct TextureImportOptions {
        bool generateMipmaps = true;
        bool flipVertical    = false;
        bool flipHorizontal  = false;
        bool linearFilter    = true;
        bool repeatWrap      = true;
    };

    // Custom Binary Texture Format (.ctex) + optional DDS export
    // Stores pre-decoded RGBA8 pixel data and GPU sampling flags for instant runtime loading without DevIL.
    class TextureImporter {
    public:
        static constexpr uint32_t MAGIC   = 0x58455443u; // 'C','T','E','X' (little-endian)
        static constexpr uint32_t VERSION = 1u;

        // Import source image via DevIL and export into custom binary .ctex
        static bool ExportFromFile(const std::string& sourceImagePath,
                                   const std::string& outputCtexPath,
                                   const TextureImportOptions& options = {});

        // Export source image directly to DDS via DevIL
        static bool ExportToDDS(const std::string& sourceImagePath,
                                const std::string& outputDdsPath);

        // Save raw RGBA8 pixel buffer directly into custom binary .ctex
        static bool SaveRaw(int width,
                            int height,
                            int bpp,
                            const uint8_t* pixels,
                            uint32_t dataSize,
                            const std::string& outputCtexPath,
                            const TextureImportOptions& options = {});

        // Read CPU pixel data & metadata from .ctex (no OpenGL/DevIL required)
        static bool LoadRaw(const std::string& ctexFilePath,
                            int& outWidth,
                            int& outHeight,
                            int& outBpp,
                            std::vector<uint8_t>& outPixels,
                            TextureImportOptions& outOptions);

        // Load .ctex directly from binary and upload to OpenGL (no DevIL required at runtime)
        static std::shared_ptr<Texture> Load(const std::string& ctexFilePath,
                                             const std::string& displayPath = "");

        // Quickly validate header magic & version
        static bool IsValid(const std::string& filePath);
    };

} // namespace Castor
