#pragma once

#include "Core/Module.h"
#include <glm/glm.hpp>

class ModuleInput : public Module {
public:
    ModuleInput();
    ~ModuleInput() override;

    bool Init() override;
    UpdateStatus PreUpdate() override;
    bool CleanUp() override;

    bool IsKeyDown(int scancode) const;
    bool IsMouseButtonDown(int button) const;
    glm::vec2 GetMousePos() const { return mousePos; }
    glm::vec2 GetMouseDelta() const { return mouseDelta; }
    float GetMouseWheel() const { return mouseWheel; }

private:
    glm::vec2 mousePos{0.0f, 0.0f};
    glm::vec2 mouseDelta{0.0f, 0.0f};
    float mouseWheel = 0.0f;
};
