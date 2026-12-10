#include "Resources/Resource.h"

namespace Castor {

    Resource::Resource(UID uid, ResourceType type)
        : uid(uid), type(type) {
    }

    const char* Resource::GetTypeString() const {
        switch (type) {
            case ResourceType::Mesh:    return "Mesh";
            case ResourceType::Texture: return "Texture";
            case ResourceType::Model:   return "Model";
            default:                    return "Unknown";
        }
    }

} // namespace Castor
