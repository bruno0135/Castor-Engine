#include "GameObject.h"
#include <algorithm>

uint32_t GameObject::GenerateUniqueId() {
    static std::atomic<uint32_t> nextId{1};
    return nextId.fetch_add(1, std::memory_order_relaxed);
}

GameObject::GameObject()
    : id(GenerateUniqueId()), name("GameObject_" + std::to_string(id)), isActive(true), parent(nullptr) {
}

GameObject::GameObject(const std::string& name, GameObject* parent)
    : id(GenerateUniqueId()), name(name.empty() ? ("GameObject_" + std::to_string(id)) : name),
      isActive(true), parent(parent) {
}

GameObject::~GameObject() {
    // When this GameObject is destroyed, all its components and children
    // are automatically destroyed via std::unique_ptr destructors in proper order.
    components.clear();
    children.clear();
}

void GameObject::SetActive(bool active) {
    if (isActive != active) {
        isActive = active;
        // Optionally notify components of state changes
        for (auto& comp : components) {
            if (comp) {
                if (isActive && comp->IsActive()) {
                    comp->Enable();
                } else if (!isActive) {
                    comp->Disable();
                }
            }
        }
    }
}

bool GameObject::IsActiveInHierarchy() const {
    if (!isActive) {
        return false;
    }
    if (parent != nullptr) {
        return parent->IsActiveInHierarchy();
    }
    return true;
}

void GameObject::Update() {
    // If this GameObject is inactive, do not update its components or children
    if (!isActive) {
        return;
    }

    // 1. Update all active components
    for (auto& comp : components) {
        if (comp && comp->IsActive()) {
            comp->Update();
        }
    }

    // 2. Propagate update to all active children
    for (auto& child : children) {
        if (child && child->IsActive()) {
            child->Update();
        }
    }
}

bool GameObject::IsDescendantOf(const GameObject* potentialAncestor) const {
    if (potentialAncestor == nullptr) {
        return false;
    }
    for (const GameObject* cur = this->parent; cur != nullptr; cur = cur->parent) {
        if (cur == potentialAncestor) {
            return true;
        }
    }
    return false;
}

void GameObject::SetParent(GameObject* newParent) {
    if (newParent == parent) {
        return;
    }
    // Prevent setting self as parent or creating cyclic parent-child loops
    if (newParent == this || (newParent != nullptr && newParent->IsDescendantOf(this))) {
        return;
    }

    if (parent != nullptr) {
        std::unique_ptr<GameObject> detached = parent->RemoveChild(this);
        if (detached) {
            if (newParent != nullptr) {
                newParent->AddChild(std::move(detached));
            } else {
                // Now a root GameObject (detached)
                // Note: detached ownership stays with caller or is discarded if not captured
            }
        }
    } else if (newParent != nullptr) {
        // Did not have a previous parent in children list
        parent = newParent;
    }
}

GameObject* GameObject::AddChild(std::unique_ptr<GameObject> child) {
    if (!child || child.get() == this) {
        return nullptr;
    }
    // Prevent cycles
    if (this->IsDescendantOf(child.get())) {
        return nullptr;
    }

    // If child already had another parent, detach it first
    if (child->parent != nullptr && child->parent != this) {
        // Child's previous parent should not retain dangling pointer
        child->parent = nullptr;
    }

    child->parent = this;
    GameObject* rawPtr = child.get();
    children.push_back(std::move(child));
    return rawPtr;
}

GameObject* GameObject::CreateChild(const std::string& childName) {
    auto child = std::make_unique<GameObject>(childName, this);
    return AddChild(std::move(child));
}

std::unique_ptr<GameObject> GameObject::RemoveChild(GameObject* child) {
    if (!child) return nullptr;

    auto it = std::find_if(children.begin(), children.end(),
        [child](const std::unique_ptr<GameObject>& ptr) {
            return ptr.get() == child;
        });

    if (it != children.end()) {
        std::unique_ptr<GameObject> found = std::move(*it);
        children.erase(it);
        found->parent = nullptr;
        return found;
    }
    return nullptr;
}

std::unique_ptr<GameObject> GameObject::RemoveChild(uint32_t childId) {
    auto it = std::find_if(children.begin(), children.end(),
        [childId](const std::unique_ptr<GameObject>& ptr) {
            return ptr && ptr->GetID() == childId;
        });

    if (it != children.end()) {
        std::unique_ptr<GameObject> found = std::move(*it);
        children.erase(it);
        found->parent = nullptr;
        return found;
    }
    return nullptr;
}

bool GameObject::DeleteChild(GameObject* child) {
    return RemoveChild(child) != nullptr;
}

bool GameObject::DeleteChild(uint32_t childId) {
    return RemoveChild(childId) != nullptr;
}

GameObject* GameObject::GetChild(size_t index) const {
    if (index < children.size()) {
        return children[index].get();
    }
    return nullptr;
}

GameObject* GameObject::FindChildByName(const std::string& childName, bool recursive) const {
    // 1. Direct search
    for (const auto& child : children) {
        if (child && child->GetName() == childName) {
            return child.get();
        }
    }

    // 2. Recursive search
    if (recursive) {
        for (const auto& child : children) {
            if (child) {
                GameObject* found = child->FindChildByName(childName, true);
                if (found != nullptr) {
                    return found;
                }
            }
        }
    }
    return nullptr;
}

GameObject* GameObject::FindChildById(uint32_t childId, bool recursive) const {
    // 1. Direct search
    for (const auto& child : children) {
        if (child && child->GetID() == childId) {
            return child.get();
        }
    }

    // 2. Recursive search
    if (recursive) {
        for (const auto& child : children) {
            if (child) {
                GameObject* found = child->FindChildById(childId, true);
                if (found != nullptr) {
                    return found;
                }
            }
        }
    }
    return nullptr;
}

Component* GameObject::GetComponent(ComponentType type) const {
    for (const auto& comp : components) {
        if (comp && comp->GetType() == type) {
            return comp.get();
        }
    }
    return nullptr;
}

bool GameObject::RemoveComponent(Component* component) {
    if (!component) return false;

    auto it = std::find_if(components.begin(), components.end(),
        [component](const std::unique_ptr<Component>& ptr) {
            return ptr.get() == component;
        });

    if (it != components.end()) {
        components.erase(it);
        return true;
    }
    return false;
}
