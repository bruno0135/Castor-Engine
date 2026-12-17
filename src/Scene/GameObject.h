#pragma once

#include <string>
#include <vector>
#include <memory>
#include <type_traits>
#include "Component.h"
#include "Renderer/AABB.h"
#include "Resources/UUID.h"

class ComponentTransform;

class GameObject {
public:
    explicit GameObject(const std::string& name = "GameObject", GameObject* parent = nullptr);
    ~GameObject();

    // Ni copiable ni movible: hijos y componentes guardan punteros a su GameObject
    // (parent, owner), que quedarian apuntando al objeto viejo tras un move.
    GameObject(const GameObject&) = delete;
    GameObject& operator=(const GameObject&) = delete;
    GameObject(GameObject&&) = delete;
    GameObject& operator=(GameObject&&) = delete;

    // --- Identidad: UID aleatorio de 64 bits que se guarda en la escena ---
    Castor::UID GetUID() const { return uid; }
    void SetUID(Castor::UID newUID) { uid = newUID; } // solo al cargar una escena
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

    // Delete child from hierarchy and destroy memory
    bool DeleteChild(GameObject* child);

    // Mueve un hijo 'offset' posiciones entre sus hermanos (orden de la jerarquia)
    bool MoveChild(GameObject* child, int offset);

    const std::vector<std::unique_ptr<GameObject>>& GetChildren() const { return children; }
    std::vector<std::unique_ptr<GameObject>>& GetChildren() { return children; }
    size_t GetChildCount() const { return children.size(); }
    GameObject* GetChild(size_t index) const;

    // Search helpers
    GameObject* FindChildByName(const std::string& childName, bool recursive = true) const;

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
    bool IsDescendantOf(const GameObject* potentialAncestor) const;
    void SetStaticInternal(bool s, bool propagateToChildren, bool& outChanged);

private:
    Castor::UID uid = Castor::INVALID_UID;
    std::string name;
    bool isActive = true;
    bool isStatic = false;

    GameObject* parent = nullptr;
    std::vector<std::unique_ptr<GameObject>> children;
    std::vector<std::unique_ptr<Component>> components;
};
