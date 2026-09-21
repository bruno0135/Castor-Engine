#pragma once

#include "Core/Module.h"
#include <imgui.h>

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
    void RenderSettingsPanel();
    void RenderHardwarePanel();
    void RenderInspectorPanel();
    void RenderConsolePanel();

    bool showSettings = true;
    bool showHardware = true;
    bool showInspector = true;
    bool showViewport = true;
    bool showConsole = true;
    bool autoScrollConsole = true;
};
