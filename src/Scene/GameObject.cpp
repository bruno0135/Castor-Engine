#include "GameObject.h"
#include "ComponentTransform.h"
#include "ComponentMesh.h"
#include "Core/Application.h"
#include "Modules/ModuleScene.h"
#include <algorithm>

uint32_t GameObject::GenerateUniqueId() {
    static uint32_t nextId = 1;
    return nextId++;
}

GameObject::GameObject()
    : id(GenerateUniqueId()), name("GameObject_" + std::to_string(id)), isActive(true), parent(nullptr) {
    AddComponent<ComponentTransform>();
}

GameObject::GameObject(const std::string& name, GameObject* parent)
    : id(GenerateUniqueId()), name(name.empty() ? ("GameObject_" + std::to_string(id)) : name),
      isActive(true), parent(parent) {
    AddComponent<ComponentTransform>();
}

GameObject::~GameObject() {
    CleanUp();
    components.clear();
    children.clear();
}

bool GameObject::Init() {
    for (auto& comp : components) {
        if (comp && comp->IsActive()) {
            if (!comp->Init()) {
                return false;
            }
        }
    }
    for (auto& child : children) {
        if (child && child->IsActive()) {
            if (!child->Init()) {
                return false;
            }
        }
    }
    return true;
}

bool GameObject::CleanUp() {
    for (auto& comp : components) {
        if (comp) {
            comp->CleanUp();
        }
    }
    for (auto& child : children) {
        if (child) {
            child->CleanUp();
        }
    }
    return true;
}

ComponentTransform* GameObject::GetTransform() const {
    return GetComponent<ComponentTransform>();
}

void GameObject::SetActive(bool active) {
    if (isActive != active) {
        isActive = active;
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

bool GameObject::IsStaticInHierarchy() const {
    if (isStatic) {
        return true;
    }
    if (parent != nullptr) {
        return parent->IsStaticInHierarchy();
    }
    return false;
}

bool GameObject::HasStaticDescendant() const {
    for (const auto& child : children) {
        if (!child) continue;
        if (child->IsStatic() || child->HasStaticDescendant()) {
            return true;
        }
    }
    return false;
}

void GameObject::SetStaticInternal(bool s, bool propagateToChildren, bool& outChanged) {
    if (isStatic != s) {
        isStatic = s;
        outChanged = true;
    }
    if (propagateToChildren) {
        for (const auto& child : children) {
            if (child) {
                child->SetStaticInternal(s, true, outChanged);
            }
        }
    }
}

void GameObject::SetStatic(bool s, bool propagateToChildren) {
    bool changed = false;
    SetStaticInternal(s, propagateToChildren, changed);
    if (changed && App && App->scene) {
        App->scene->OnStaticStateChanged();
    }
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

void GameObject::GameUpdate(float gameDeltaTime) {
    if (!isActive) {
        return;
    }
    for (auto& comp : components) {
        if (comp && comp->IsActive()) {
            comp->GameUpdate(gameDeltaTime);
        }
    }
    for (auto& child : children) {
        if (child && child->IsActive()) {
            child->GameUpdate(gameDeltaTime);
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
    if (App && App->scene && App->scene->IsInPlayMode() && IsStaticInHierarchy()) {
        return;
    }
    // Prevent setting self as parent or creating cyclic parent-child loops
    if (newParent == this || (newParent != nullptr && newParent->IsDescendantOf(this))) {
        return;
    }

    // If newParent is null, fallback to the scene root (unless this is the scene root itself)
    if (newParent == nullptr && App && App->GetRootGameObject() && this != App->GetRootGameObject()) {
        newParent = App->GetRootGameObject();
        if (newParent == parent) {
            return;
        }
    }

    // Capture current world transform before reparenting
    ComponentTransform* transform = GetComponent<ComponentTransform>();
    glm::mat4 currentWorldMatrix = transform ? transform->GetGlobalMatrix() : glm::mat4(1.0f);

    // Calculate new local matrix relative to new parent to preserve world position/rotation/scale
    glm::mat4 newParentWorldMatrix = glm::mat4(1.0f);
    if (newParent != nullptr) {
        ComponentTransform* parentTransform = newParent->GetComponent<ComponentTransform>();
        if (parentTransform) {
            newParentWorldMatrix = parentTransform->GetGlobalMatrix();
        }
    }

    glm::mat4 newLocalMatrix = glm::inverse(newParentWorldMatrix) * currentWorldMatrix;

    if (parent != nullptr) {
        std::unique_ptr<GameObject> detached = parent->RemoveChild(this);
        if (detached) {
            if (newParent != nullptr) {
                newParent->AddChild(std::move(detached));
            }
        }
    } else if (newParent != nullptr) {
        parent = newParent;
        if (transform) {
            transform->MarkDirty();
        }
    }

    // Apply the new local matrix so the object keeps its world position, rotation, and scale!
    if (transform) {
        transform->SetLocalMatrix(newLocalMatrix);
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
        child->parent = nullptr;
    }

    child->parent = this;
    if (auto* t = child->GetComponent<ComponentTransform>()) {
        t->MarkDirty();
    }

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
        if (auto* t = found->GetComponent<ComponentTransform>()) {
            t->MarkDirty();
        }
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
        if (auto* t = found->GetComponent<ComponentTransform>()) {
            t->MarkDirty();
        }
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
        (*it)->CleanUp();
        components.erase(it);
        return true;
    }
    return false;
}

AABB GameObject::GetLocalAABB() const {
    if (auto* meshComp = GetComponent<ComponentMesh>()) {
        return meshComp->GetLocalAABB();
    }
    return AABB();
}

AABB GameObject::GetGlobalAABB() const {
    AABB totalAABB;
    if (auto* meshComp = GetComponent<ComponentMesh>()) {
        if (meshComp->IsActive()) {
            totalAABB.Enclose(meshComp->GetGlobalAABB());
        }
    }
    for (const auto& child : children) {
        if (child && child->IsActive()) {
            totalAABB.Enclose(child->GetGlobalAABB());
        }
    }
    return totalAABB;
}

bool GameObject::IntersectRay(const Ray& worldRay, float& outHitDist, GameObject*& outHitGO, bool testTriangles) const {
    if (!IsActiveInHierarchy()) return false;

    float closestDist = std::numeric_limits<float>::max();
    GameObject* bestGO = nullptr;
    bool anyHit = false;

    if (auto* meshComp = GetComponent<ComponentMesh>()) {
        float hitDist = 0.0f;
        if (meshComp->IntersectRay(worldRay, hitDist, testTriangles)) {
            if (hitDist > 0.0001f && hitDist < closestDist) {
                closestDist = hitDist;
                bestGO = const_cast<GameObject*>(this);
                anyHit = true;
            }
        }
    }

    for (const auto& child : children) {
        if (!child || !child->IsActive()) continue;
        float childDist = 0.0f;
        GameObject* childHitGO = nullptr;
        if (child->IntersectRay(worldRay, childDist, childHitGO, testTriangles)) {
            if (childDist > 0.0001f && childDist < closestDist) {
                closestDist = childDist;
                bestGO = childHitGO;
                anyHit = true;
            }
        }
    }

    if (anyHit) {
        outHitDist = closestDist;
        outHitGO = bestGO;
        return true;
    }
    return false;
}
