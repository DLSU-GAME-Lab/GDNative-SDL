#pragma once

// ---------------------------------------------------------------------------
// ResourceDebugPanel: an ImGui window that lists every manager's resources with
// type, state, reference count, memory and path. Hidden by default, F3 toggles it
// (Runner handles the key). Call draw() once per frame between the ImGui new
// frame and the ImGui render, next to the metrics window.
// ---------------------------------------------------------------------------
class ResourceDebugPanel
{
public:
    static void draw();
    static void toggle();
    static void setVisible(bool bVisible);
    static bool isVisible();
};
