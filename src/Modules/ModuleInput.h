#pragma once

#include "Core/Module.h"
#include <glm/glm.hpp>
#include <string>
#include <vector>

class ModuleInput : public Module {
public:
    ModuleInput();
    ~ModuleInput() override;

    bool Init() override;
    UpdateStatus PreUpdate() override;
    bool CleanUp() override;

    bool IsKeyDown(int scancode) const;
    bool IsKeyPressed(int scancode) const;
    bool IsMouseButtonDown(int button) const;
    bool IsLeftMouseDown() const { return IsMouseButtonDown(1); }
    bool IsMiddleMouseDown() const { return IsMouseButtonDown(2); }
    bool IsRightMouseDown() const { return IsMouseButtonDown(3); }

    glm::vec2 GetMousePos() const { return mousePos; }
    glm::vec2 GetMouseDelta() const { return mouseDelta; }
    float GetMouseWheel() const { return mouseWheel; }

    // Archivos soltados sobre la ventana desde el explorador (solo el frame en que acaba el arrastre)
    const std::vector<std::string>& GetDroppedFiles() const { return droppedFiles; }

private:
    glm::vec2 mousePos{0.0f, 0.0f};
    glm::vec2 mouseDelta{0.0f, 0.0f};
    float mouseWheel = 0.0f;
    std::vector<bool> prevKeyboardState;
    std::vector<bool> currentKeyboardState;
    std::vector<std::string> pendingDroppedFiles;
    std::vector<std::string> droppedFiles;
    bool dropSessionActive = false;
};
