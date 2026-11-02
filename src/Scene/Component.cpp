#include "Component.h"
#include "GameObject.h"

Component::Component(GameObject* owner, ComponentType type)
    : owner(owner), type(type), isActive(true) {
}

bool Component::Init() {
    return true;
}

void Component::Update() {
}

bool Component::CleanUp() {
    return true;
}

void Component::Enable() {
    isActive = true;
}

void Component::Disable() {
    isActive = false;
}

void Component::SetActive(bool active) {
    if (isActive != active) {
        isActive = active;
        if (isActive) {
            Enable();
        } else {
            Disable();
        }
    }
}

const char* Component::GetTypeName() const {
    switch (type) {
        case ComponentType::Transform: return "Transform";
        case ComponentType::Mesh:      return "Mesh";
        case ComponentType::Texture:   return "Texture";
        case ComponentType::Camera:    return "Camera";
        case ComponentType::Custom:    return "Custom";
        default:                       return "Unknown";
    }
}
