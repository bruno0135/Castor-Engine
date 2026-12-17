#include "Resources/AssetMeta.h"
#include "Core/Globals.h"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace Castor {

    namespace {
        std::string Trim(const std::string& s) {
            size_t start = s.find_first_not_of(" \t\r\n");
            if (start == std::string::npos) return {};
            size_t end = s.find_last_not_of(" \t\r\n");
            return s.substr(start, end - start + 1);
        }

        bool ParseBool(const std::string& v, bool fallback) {
            std::string lower = Trim(v);
            std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
            if (lower == "true" || lower == "1" || lower == "yes") return true;
            if (lower == "false" || lower == "0" || lower == "no") return false;
            return fallback;
        }

        const char* ResourceTypeToMetaString(ResourceType type) {
            switch (type) {
                case ResourceType::Mesh:    return "Mesh";
                case ResourceType::Texture: return "Texture";
                case ResourceType::Model:   return "Model";
                default:                    return "Unknown";
            }
        }

        ResourceType MetaStringToResourceType(const std::string& str) {
            std::string s = Trim(str);
            if (s == "Mesh")    return ResourceType::Mesh;
            if (s == "Texture") return ResourceType::Texture;
            if (s == "Model")   return ResourceType::Model;
            return ResourceType::Unknown;
        }
    } // namespace

    std::string AssetMetaSerializer::GetMetaPath(const std::string& assetPath) {
        return assetPath + ".meta";
    }

    int64_t AssetMetaSerializer::GetFileTimestamp(const std::string& filePath) {
        std::error_code ec;
        if (!std::filesystem::exists(filePath, ec)) return 0;
        auto ftime = std::filesystem::last_write_time(filePath, ec);
        if (ec) return 0;
        return static_cast<int64_t>(ftime.time_since_epoch().count());
    }

    ResourceType AssetMetaSerializer::DetectAssetType(const std::string& filePath) {
        std::string ext = std::filesystem::path(filePath).extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

        if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" ||
            ext == ".tga" || ext == ".bmp" || ext == ".dds") {
            return ResourceType::Texture;
        }
        if (ext == ".fbx" || ext == ".obj" || ext == ".dae" ||
            ext == ".blend" || ext == ".3ds" || ext == ".ply" ||
            ext == ".stl" || ext == ".gltf" || ext == ".glb") {
            return ResourceType::Model;
        }
        if (ext == ".cmesh") {
            return ResourceType::Mesh;
        }
        return ResourceType::Unknown;
    }

    bool AssetMetaSerializer::Save(const AssetMeta& meta, const std::string& metaFilePath) {
        std::filesystem::path p(metaFilePath);
        if (p.has_parent_path()) {
            std::error_code ec;
            std::filesystem::create_directories(p.parent_path(), ec);
        }

        std::ofstream file(metaFilePath, std::ios::trunc);
        if (!file.is_open()) {
            LOG("[AssetMeta Error] Cannot write meta file '{}'", metaFilePath);
            return false;
        }

        file << "version=" << meta.version << "\n";
        file << "uuid=" << UUID::ToHexString(meta.uid) << "\n";
        file << "type=" << ResourceTypeToMetaString(meta.type) << "\n";
        file << "assetPath=" << meta.assetPath << "\n";
        file << "libraryFile=" << meta.libraryFile << "\n";
        file << "sourceTimestamp=" << meta.sourceTimestamp << "\n";

        if (meta.type == ResourceType::Texture) {
            file << "tex.generateMipmaps=" << (meta.textureOptions.generateMipmaps ? "true" : "false") << "\n";
            file << "tex.flipVertical=" << (meta.textureOptions.flipVertical ? "true" : "false") << "\n";
            file << "tex.flipHorizontal=" << (meta.textureOptions.flipHorizontal ? "true" : "false") << "\n";
            file << "tex.linearFilter=" << (meta.textureOptions.linearFilter ? "true" : "false") << "\n";
            file << "tex.repeatWrap=" << (meta.textureOptions.repeatWrap ? "true" : "false") << "\n";
        } else if (meta.type == ResourceType::Model) {
            file << "model.importScale=" << meta.modelOptions.importScale << "\n";
            file << "model.axisConversion=" << static_cast<int>(meta.modelOptions.axisConversion) << "\n";
            file << "model.ignoreCameras=" << (meta.modelOptions.ignoreCameras ? "true" : "false") << "\n";
            file << "model.ignoreLights=" << (meta.modelOptions.ignoreLights ? "true" : "false") << "\n";
            file << "model.flipUVs=" << (meta.modelOptions.flipUVs ? "true" : "false") << "\n";
            file << "model.genSmoothNormals=" << (meta.modelOptions.genSmoothNormals ? "true" : "false") << "\n";
            file << "model.joinIdenticalVertices=" << (meta.modelOptions.joinIdenticalVertices ? "true" : "false") << "\n";
            file << "model.importTextures=" << (meta.modelOptions.importTextures ? "true" : "false") << "\n";
            file << "subMeshCount=" << meta.subMeshes.size() << "\n";
            for (size_t i = 0; i < meta.subMeshes.size(); ++i) {
                file << "subMesh." << i << ".uid=" << UUID::ToHexString(meta.subMeshes[i].uid) << "\n";
                file << "subMesh." << i << ".name=" << meta.subMeshes[i].name << "\n";
                file << "subMesh." << i << ".libraryFile=" << meta.subMeshes[i].libraryFile << "\n";
            }
        }

        return file.good();
    }

    bool AssetMetaSerializer::Load(const std::string& metaFilePath, AssetMeta& outMeta) {
        std::ifstream file(metaFilePath);
        if (!file.is_open()) {
            return false;
        }

        outMeta = AssetMeta{};
        std::string line;
        while (std::getline(file, line)) {
            line = Trim(line);
            if (line.empty() || line[0] == '#') continue;

            size_t eq = line.find('=');
            if (eq == std::string::npos) continue;

            std::string key = Trim(line.substr(0, eq));
            std::string val = Trim(line.substr(eq + 1));

            if (key == "version") {
                try { outMeta.version = static_cast<uint32_t>(std::stoul(val)); } catch (...) {}
            } else if (key == "uuid") {
                outMeta.uid = UUID::FromHexString(val);
            } else if (key == "type") {
                outMeta.type = MetaStringToResourceType(val);
            } else if (key == "assetPath") {
                outMeta.assetPath = val;
            } else if (key == "libraryFile") {
                outMeta.libraryFile = val;
            } else if (key == "sourceTimestamp") {
                try { outMeta.sourceTimestamp = std::stoll(val); } catch (...) {}
            } else if (key == "tex.generateMipmaps") {
                outMeta.textureOptions.generateMipmaps = ParseBool(val, true);
            } else if (key == "tex.flipVertical") {
                outMeta.textureOptions.flipVertical = ParseBool(val, false);
            } else if (key == "tex.flipHorizontal") {
                outMeta.textureOptions.flipHorizontal = ParseBool(val, false);
            } else if (key == "tex.linearFilter") {
                outMeta.textureOptions.linearFilter = ParseBool(val, true);
            } else if (key == "tex.repeatWrap") {
                outMeta.textureOptions.repeatWrap = ParseBool(val, true);
            } else if (key == "model.importScale") {
                try { outMeta.modelOptions.importScale = std::stof(val); } catch (...) {}
            } else if (key == "model.axisConversion") {
                try {
                    const int axis = std::stoi(val);
                    if (axis >= 0 && axis <= static_cast<int>(ModelAxisConversion::YUpToZUp)) {
                        outMeta.modelOptions.axisConversion = static_cast<ModelAxisConversion>(axis);
                    }
                } catch (...) {}
            } else if (key == "model.ignoreCameras") {
                outMeta.modelOptions.ignoreCameras = ParseBool(val, true);
            } else if (key == "model.ignoreLights") {
                outMeta.modelOptions.ignoreLights = ParseBool(val, true);
            } else if (key == "model.flipUVs") {
                outMeta.modelOptions.flipUVs = ParseBool(val, false);
            } else if (key == "model.genSmoothNormals") {
                outMeta.modelOptions.genSmoothNormals = ParseBool(val, true);
            } else if (key == "model.joinIdenticalVertices") {
                outMeta.modelOptions.joinIdenticalVertices = ParseBool(val, true);
            } else if (key == "model.importTextures") {
                outMeta.modelOptions.importTextures = ParseBool(val, true);
            } else if (key == "subMeshCount") {
                try {
                    size_t count = std::stoull(val);
                    if (count <= 4096) outMeta.subMeshes.resize(count);
                } catch (...) {}
            } else if (key.rfind("subMesh.", 0) == 0) {
                size_t dot1 = 8;
                size_t dot2 = key.find('.', dot1);
                if (dot2 != std::string::npos) {
                    try {
                        size_t idx = std::stoull(key.substr(dot1, dot2 - dot1));
                        if (idx < 4096) {
                            if (idx >= outMeta.subMeshes.size()) outMeta.subMeshes.resize(idx + 1);
                            std::string field = key.substr(dot2 + 1);
                            if (field == "uid") {
                                outMeta.subMeshes[idx].uid = UUID::FromHexString(val);
                            } else if (field == "name") {
                                outMeta.subMeshes[idx].name = val;
                            } else if (field == "libraryFile") {
                                outMeta.subMeshes[idx].libraryFile = val;
                            }
                        }
                    } catch (...) {}
                }
            }
        }

        return outMeta.IsValid();
    }

} // namespace Castor
