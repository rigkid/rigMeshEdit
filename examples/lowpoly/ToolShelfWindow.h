#pragma once

#include "IWindow.h"
#include "app.h"

#include "core/IMui.h"

/**
 * @brief Blender-style left tool strip — modes, transform tools, Face topo ops.
 */
class ToolShelfWindow : public rigkit::IWindow {
  public:
	ToolShelfWindow();

	void setEditModePtr(MeshEditMode* mode) { m_editMode = mode; }

	/** @brief Spawn a mesh primitive (cube/plane/triangle/pyramid/octahedron). */
	void addPrimitive(const char* kind);

  protected:
	void renderContents() override;

  private:
	bool toolButton(const char* id, const char* label, bool active);
	void setGizmoOp(rigkit::IMui::GizmoOp op);
	void runFaceOp(const char* name);

	MeshEditMode* m_editMode = nullptr;
	float m_extrudeDistance = 0.25f;
	float m_insetAmount = 0.25f;
	int m_addSerial = 0;
};
