#include "Resources/TextureImporter.h"
#include "Renderer/TextureLoader.h"
#include "Core/Globals.h"
#include <IL/il.h>
#include <IL/ilu.h>
#include <glad/glad.h>
#include <filesystem>
#include <fstream>

namespace Castor {

    namespace {
        #pragma pack(push, 1)
        struct TextureBinaryHeader {
            uint32_t magic = TextureImporter::MAGIC;
            uint32_t version = TextureImporter::VERSION;
            int32_t width = 0;
            int32_t height = 0;
            int32_t bpp = 4;
            uint32_t glInternalFormat = GL_RGBA8;
            uint32_t glFormat = GL_RGBA;
            uint32_t dataSize = 0;
            uint32_t flags = 0;
        };
        #pragma pack(pop)

        static_assert(sizeof(TextureBinaryHeader) == 36, "TextureBinaryHeader must remain 36 bytes");

        enum TextureFlags : uint32_t {
            TEX_FLAG_MIPMAPS       = 1u << 0,
            TEX_FLAG_FLIP_VERTICAL = 1u << 1,
            TEX_FLAG_LINEAR_FILTER = 1u << 2,
            TEX_FLAG_REPEAT_WRAP   = 1u << 3,
            TEX_FLAG_FLIP_HORIZONTAL = 1u << 4
        };

        uint32_t PackOptions(const TextureImportOptions& opt) {
            uint32_t f = 0;
            if (opt.generateMipmaps) f |= TEX_FLAG_MIPMAPS;
            if (opt.flipVertical)    f |= TEX_FLAG_FLIP_VERTICAL;
            if (opt.linearFilter)    f |= TEX_FLAG_LINEAR_FILTER;
            if (opt.repeatWrap)      f |= TEX_FLAG_REPEAT_WRAP;
            if (opt.flipHorizontal)  f |= TEX_FLAG_FLIP_HORIZONTAL;
            return f;
        }

        TextureImportOptions UnpackOptions(uint32_t flags) {
            TextureImportOptions opt;
            opt.generateMipmaps = (flags & TEX_FLAG_MIPMAPS) != 0;
            opt.flipVertical    = (flags & TEX_FLAG_FLIP_VERTICAL) != 0;
            opt.linearFilter    = (flags & TEX_FLAG_LINEAR_FILTER) != 0;
            opt.repeatWrap      = (flags & TEX_FLAG_REPEAT_WRAP) != 0;
            opt.flipHorizontal  = (flags & TEX_FLAG_FLIP_HORIZONTAL) != 0;
            return opt;
        }
    } // namespace

    bool TextureImporter::ExportFromFile(const std::string& sourceImagePath,
                                         const std::string& outputCtexPath,
                                         const TextureImportOptions& options) {
        if (!TextureLoader::IsInitialized() && !TextureLoader::InitDevIL()) {
            LOG("[TextureImporter Error] DevIL is not initialized.");
            return false;
        }

        if (!std::filesystem::exists(sourceImagePath)) {
            LOG("[TextureImporter Error] Source image does not exist: '{}'", sourceImagePath);
            return false;
        }

        ILuint imageID = 0;
        ilGenImages(1, &imageID);
        ilBindImage(imageID);

        if (options.flipVertical) {
            ilOriginFunc(IL_ORIGIN_UPPER_LEFT);
        } else {
            ilOriginFunc(IL_ORIGIN_LOWER_LEFT);
        }

        if (!ilLoadImage(sourceImagePath.c_str())) {
            ILenum err = ilGetError();
            LOG("[TextureImporter Error] DevIL failed to load '{}': {}",
                sourceImagePath, reinterpret_cast<const char*>(iluErrorString(err)));
            ilOriginFunc(IL_ORIGIN_LOWER_LEFT);
            ilDeleteImages(1, &imageID);
            return false;
        }

        ilOriginFunc(IL_ORIGIN_LOWER_LEFT);

        if (!ilConvertImage(IL_RGBA, IL_UNSIGNED_BYTE)) {
            ILenum err = ilGetError();
            LOG("[TextureImporter Error] DevIL failed converting '{}' to RGBA8: {}",
                sourceImagePath, reinterpret_cast<const char*>(iluErrorString(err)));
            ilDeleteImages(1, &imageID);
            return false;
        }

        // Flip X: espejo horizontal de los pixeles (el flip Y se resuelve con el origen de DevIL)
        if (options.flipHorizontal && !iluMirror()) {
            LOG("[TextureImporter Warning] Could not mirror '{}' horizontally", sourceImagePath);
        }

        ILint width = ilGetInteger(IL_IMAGE_WIDTH);
        ILint height = ilGetInteger(IL_IMAGE_HEIGHT);
        ILint bpp = ilGetInteger(IL_IMAGE_BYTES_PER_PIXEL);
        ILubyte* data = ilGetData();

        if (!data || width <= 0 || height <= 0 || bpp <= 0) {
            LOG("[TextureImporter Error] Invalid image dimensions or pixel data for '{}'", sourceImagePath);
            ilDeleteImages(1, &imageID);
            return false;
        }

        uint32_t dataSize = static_cast<uint32_t>(width) * static_cast<uint32_t>(height) * static_cast<uint32_t>(bpp);
        bool ok = SaveRaw(width, height, bpp, data, dataSize, outputCtexPath, options);

        ilDeleteImages(1, &imageID);
        return ok;
    }

    bool TextureImporter::ExportToDDS(const std::string& sourceImagePath,
                                      const std::string& outputDdsPath) {
        if (!TextureLoader::IsInitialized() && !TextureLoader::InitDevIL()) {
            return false;
        }

        if (!std::filesystem::exists(sourceImagePath)) {
            LOG("[TextureImporter Error] Source image for DDS export does not exist: '{}'", sourceImagePath);
            return false;
        }

        std::filesystem::path outPath(outputDdsPath);
        if (outPath.has_parent_path()) {
            std::error_code ec;
            std::filesystem::create_directories(outPath.parent_path(), ec);
        }

        ILuint imageID = 0;
        ilGenImages(1, &imageID);
        ilBindImage(imageID);

        if (!ilLoadImage(sourceImagePath.c_str())) {
            ILenum err = ilGetError();
            LOG("[TextureImporter Error] Failed loading '{}' for DDS export: {}",
                sourceImagePath, reinterpret_cast<const char*>(iluErrorString(err)));
            ilDeleteImages(1, &imageID);
            return false;
        }

        ilEnable(IL_FILE_OVERWRITE);
        ilSetInteger(IL_DXTC_FORMAT, IL_DXT5);
        ILboolean saved = ilSave(IL_DDS, outputDdsPath.c_str());
        if (!saved) {
            ILenum err = ilGetError();
            LOG("[TextureImporter Error] Failed saving DDS '{}': {}",
                outputDdsPath, reinterpret_cast<const char*>(iluErrorString(err)));
            ilDeleteImages(1, &imageID);
            return false;
        }

        ilDeleteImages(1, &imageID);
        LOG("[TextureImporter] Exported DDS texture -> '{}'", outputDdsPath);
        return true;
    }

    bool TextureImporter::SaveRaw(int width,
                                  int height,
                                  int bpp,
                                  const uint8_t* pixels,
                                  uint32_t dataSize,
                                  const std::string& outputCtexPath,
                                  const TextureImportOptions& options) {
        if (!pixels || width <= 0 || height <= 0 || bpp <= 0 || dataSize == 0) {
            LOG("[TextureImporter Error] Invalid pixel buffer passed to SaveRaw.");
            return false;
        }

        std::filesystem::path outPath(outputCtexPath);
        if (outPath.has_parent_path()) {
            std::error_code ec;
            std::filesystem::create_directories(outPath.parent_path(), ec);
        }

        std::ofstream file(outputCtexPath, std::ios::binary | std::ios::trunc);
        if (!file.is_open()) {
            LOG("[TextureImporter Error] Cannot open output file for writing: '{}'", outputCtexPath);
            return false;
        }

        TextureBinaryHeader header;
        header.magic = MAGIC;
        header.version = VERSION;
        header.width = width;
        header.height = height;
        header.bpp = bpp;
        header.glInternalFormat = GL_RGBA8;
        header.glFormat = GL_RGBA;
        header.dataSize = dataSize;
        header.flags = PackOptions(options);

        file.write(reinterpret_cast<const char*>(&header), sizeof(header));
        file.write(reinterpret_cast<const char*>(pixels), static_cast<std::streamsize>(dataSize));

        if (!file.good()) {
            LOG("[TextureImporter Error] Write failure while saving '{}'", outputCtexPath);
            return false;
        }

        LOG("[TextureImporter] Exported custom binary texture ({}x{}, {} bytes) -> '{}'",
            width, height, dataSize, outputCtexPath);
        return true;
    }

    bool TextureImporter::LoadRaw(const std::string& ctexFilePath,
                                  int& outWidth,
                                  int& outHeight,
                                  int& outBpp,
                                  std::vector<uint8_t>& outPixels,
                                  TextureImportOptions& outOptions) {
        std::ifstream file(ctexFilePath, std::ios::binary);
        if (!file.is_open()) {
            LOG("[TextureImporter Error] Cannot open texture file: '{}'", ctexFilePath);
            return false;
        }

        TextureBinaryHeader header;
        file.read(reinterpret_cast<char*>(&header), sizeof(header));
        if (!file || header.magic != MAGIC) {
            LOG("[TextureImporter Error] Invalid magic header in '{}'", ctexFilePath);
            return false;
        }
        if (header.version != VERSION) {
            LOG("[TextureImporter Error] Unsupported texture version {} in '{}'", header.version, ctexFilePath);
            return false;
        }
        if (header.width <= 0 || header.height <= 0 || header.bpp <= 0 || header.dataSize == 0) {
            LOG("[TextureImporter Error] Invalid texture dimensions in '{}'", ctexFilePath);
            return false;
        }

        uint64_t expectedBytes = static_cast<uint64_t>(header.width) * static_cast<uint64_t>(header.height) * static_cast<uint64_t>(header.bpp);
        if (expectedBytes != header.dataSize) {
            LOG("[TextureImporter Error] Mismatched pixel buffer size in '{}'", ctexFilePath);
            return false;
        }

        outWidth = header.width;
        outHeight = header.height;
        outBpp = header.bpp;
        outOptions = UnpackOptions(header.flags);

        outPixels.resize(header.dataSize);
        file.read(reinterpret_cast<char*>(outPixels.data()), static_cast<std::streamsize>(header.dataSize));
        if (!file) {
            LOG("[TextureImporter Error] Unexpected EOF reading pixel data in '{}'", ctexFilePath);
            outPixels.clear();
            return false;
        }

        return true;
    }

    std::shared_ptr<Texture> TextureImporter::Load(const std::string& ctexFilePath,
                                                   const std::string& displayPath) {
        int width = 0, height = 0, bpp = 0;
        std::vector<uint8_t> pixels;
        TextureImportOptions options;

        if (!LoadRaw(ctexFilePath, width, height, bpp, pixels, options)) {
            return nullptr;
        }

        GLuint textureID = 0;
        glGenTextures(1, &textureID);
        glBindTexture(GL_TEXTURE_2D, textureID);

        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());

        if (options.generateMipmaps) {
            glGenerateMipmap(GL_TEXTURE_2D);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                            options.linearFilter ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_NEAREST);
        } else {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                            options.linearFilter ? GL_LINEAR : GL_NEAREST);
        }

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, options.linearFilter ? GL_LINEAR : GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, options.repeatWrap ? GL_REPEAT : GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, options.repeatWrap ? GL_REPEAT : GL_CLAMP_TO_EDGE);

        glBindTexture(GL_TEXTURE_2D, 0);

        std::string storedPath = displayPath.empty() ? ctexFilePath : displayPath;
        LOG("[TextureImporter] Loaded custom binary texture '{}' ({}x{}, GL_ID: {})",
            ctexFilePath, width, height, textureID);

        return std::make_shared<Texture>(textureID, width, height, bpp, storedPath, "CTEX/RGBA8");
    }

    bool TextureImporter::IsValid(const std::string& filePath) {
        std::ifstream file(filePath, std::ios::binary);
        if (!file.is_open()) return false;

        TextureBinaryHeader header;
        file.read(reinterpret_cast<char*>(&header), sizeof(header));
        return file && header.magic == MAGIC && header.version == VERSION;
    }

} // namespace Castor
