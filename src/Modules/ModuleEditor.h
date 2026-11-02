#pragma once

#include "Core/Module.h"
#include <imgui.h>

class GameObject;

class ModuleEditor : public Module {
public:
    ModuleEditor();
    ~ModuleEditor() override;

    bool Init() override;
    UpdateStatus PreUpdate() override;
    UpdateStatus Update() override;
    UpdateStatus PostUpdate() override;
    bool CleanUp() override;

private:
    void RenderDockspace();
    void RenderViewportPanel();
    void RenderHierarchyPanel();
    void RenderInspectorPanel();
    void RenderSettingsPanel();
    void RenderHardwarePanel();
    void RenderConsolePanel();

    void RenderHierarchyNode(GameObject* go, const char* searchFilter, GameObject*& toDelete);

    bool showHierarchy = true;
    bool showInspector = true;
    bool showSettings = true;
    bool showHardware = true;
    bool showViewport = true;
    bool showConsole = true;
    bool autoScrollConsole = true;
};
