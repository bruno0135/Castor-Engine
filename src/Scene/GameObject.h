#pragma once

#include <string>
#include <vector>
#include <memory>
#include <type_traits>
#include "Component.h"
#include "Renderer/AABB.h"

class ComponentTransform;

class GameObject {
public:
    GameObject();
    explicit GameObject(const std::string& name, GameObject* parent = nullptr);
    ~GameObject();

    // GameObjects cannot be copied to prevent accidental slicing and duplicate IDs
    GameObject(const GameObject&) = delete;
    GameObject& operator=(const GameObject&) = delete;

    // Move semantics
    GameObject(GameObject&&) noexcept = default;
    GameObject& operator=(GameObject&&) noexcept = default;

    // --- State variables ---
    uint32_t GetID() const { return id; }
    const std::string& GetName() const { return name; }
    void SetName(const std::string& newName) { name = newName; }

    bool IsActive() const { return isActive; }
    void SetActive(bool active);
    bool IsActiveInHierarchy() const;

    bool IsStatic() const { return isStatic; }
    bool IsStaticInHierarchy() const;
    bool HasStaticDescendant() const;
    void SetStatic(bool s, bool propagateToChildren = false);

    // --- Lifecycle & Update ---
    bool Init();
    void Update();
    // Recorre la jerarquia llamando Component::GameUpdate (solo en modo Play)
    void GameUpdate(float gameDeltaTime);
    bool CleanUp();

    // --- Transform convenience ---
    ComponentTransform* GetTransform() const;

    // --- Bounding Volumes (AABB) & Ray Intersection ---
    AABB GetLocalAABB() const;
    AABB GetGlobalAABB() const;
    bool IntersectRay(const struct Ray& worldRay, float& outHitDist, GameObject*& outHitGO, bool testTriangles = true) const;

    // --- Hierarchy (Parent / Children) ---
    GameObject* GetParent() const { return parent; }
    void SetParent(GameObject* newParent);

    // Add child ownership to this GameObject
    GameObject* AddChild(std::unique_ptr<GameObject> child);
    // Helper to create and attach child in one call
    GameObject* CreateChild(const std::string& childName = "GameObject");

    // Remove child without deleting (transfers ownership to caller)
    std::unique_ptr<GameObject> RemoveChild(GameObject* child);
    std::unique_ptr<GameObject> RemoveChild(uint32_t childId);

    // Delete child from hierarchy and destroy memory
    bool DeleteChild(GameObject* child);
    bool DeleteChild(uint32_t childId);

    const std::vector<std::unique_ptr<GameObject>>& GetChildren() const { return children; }
    std::vector<std::unique_ptr<GameObject>>& GetChildren() { return children; }
    size_t GetChildCount() const { return children.size(); }
    GameObject* GetChild(size_t index) const;

    // Search helpers
    GameObject* FindChildByName(const std::string& childName, bool recursive = true) const;
    GameObject* FindChildById(uint32_t childId, bool recursive = true) const;

    // --- Component Management ---
    template<typename T, typename... Args>
    T* AddComponent(Args&&... args) {
        static_assert(std::is_base_of_v<Component, T>, "T must derive from Component");
        if constexpr (std::is_same_v<T, ComponentTransform>) {
            if (T* existing = GetComponent<T>()) {
                return existing;
            }
        }
        auto comp = std::make_unique<T>(this, std::forward<Args>(args)...);
        T* ptr = comp.get();
        ptr->Init();
        components.push_back(std::move(comp));
        return ptr;
    }

    template<typename T>
    T* GetComponent() const {
        static_assert(std::is_base_of_v<Component, T>, "T must derive from Component");
        for (const auto& comp : components) {
            if (T* casted = dynamic_cast<T*>(comp.get())) {
                return casted;
            }
        }
        return nullptr;
    }

    template<typename T>
    std::vector<T*> GetComponents() const {
        static_assert(std::is_base_of_v<Component, T>, "T must derive from Component");
        std::vector<T*> result;
        for (const auto& comp : components) {
            if (T* casted = dynamic_cast<T*>(comp.get())) {
                result.push_back(casted);
            }
        }
        return result;
    }

    Component* GetComponent(ComponentType type) const;

    template<typename T>
    bool RemoveComponent() {
        static_assert(std::is_base_of_v<Component, T>, "T must derive from Component");
        for (auto it = components.begin(); it != components.end(); ++it) {
            if (dynamic_cast<T*>(it->get())) {
                (*it)->CleanUp();
                components.erase(it);
                return true;
            }
        }
        return false;
    }

    bool RemoveComponent(Component* component);
    const std::vector<std::unique_ptr<Component>>& GetAllComponents() const { return components; }

private:
    static uint32_t GenerateUniqueId();

    bool IsDescendantOf(const GameObject* potentialAncestor) const;
    void SetStaticInternal(bool s, bool propagateToChildren, bool& outChanged);

private:
    uint32_t id = 0;
    std::string name;
    bool isActive = true;
    bool isStatic = false;

    GameObject* parent = nullptr;
    std::vector<std::unique_ptr<GameObject>> children;
    std::vector<std::unique_ptr<Component>> components;
};
