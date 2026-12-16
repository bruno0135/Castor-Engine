#pragma once

#include <string>

class GameObject;

enum class ComponentType {
    Transform = 0,
    Mesh,
    Texture,
    Camera,
    Custom
};

class Component {
public:
    Component(GameObject* owner, ComponentType type);
    virtual ~Component() = default;

    // Lifecycle
    virtual bool Init();
    virtual void Update();
    // Logica de juego: solo se llama mientras la escena esta en Play (no en pausa ni en edicion)
    virtual void GameUpdate(float gameDeltaTime) { (void)gameDeltaTime; }
    virtual bool CleanUp();

    // Activation
    virtual void Enable();
    virtual void Disable();

    bool IsActive() const { return isActive; }
    void SetActive(bool active);

    ComponentType GetType() const { return type; }
    const char* GetTypeName() const;
    GameObject* GetOwner() const { return owner; }

protected:
    GameObject* owner = nullptr;
    ComponentType type = ComponentType::Custom;
    bool isActive = true;
};
