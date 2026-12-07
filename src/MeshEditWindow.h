#pragma once

#if defined(RIGMESHEDIT_HAS_IMGUI)
#include <imgui.h>
#include <imfilebrowser.h>

#include "ecs/MEcs.h"
#include "ImGuiPanel.h"
#include "MeshGizmo.h"

namespace rigkit {

/**
 * @brief Author window - meshes, OBJ + .rig scene IO, gizmo mode.
 */
class MeshEditWindow : public ImGuiPanel {
  public:
	MeshEditWindow();

  protected:
	void renderContents() override;

  private:
	void clearSelection(MEcs& ecs);
	void selectOnly(MEcs& ecs, entt::entity entity);
	void ensureDocument(MEcs& ecs, const std::string& pathHint);

	ImGui::FileBrowser m_openDialog{ImGuiFileBrowserFlags_CloseOnEsc};
	ImGui::FileBrowser m_saveDialog{ImGuiFileBrowserFlags_EnterNewFilename |
									ImGuiFileBrowserFlags_CreateNewDir |
									ImGuiFileBrowserFlags_CloseOnEsc};
	ImGui::FileBrowser m_openRigDialog{ImGuiFileBrowserFlags_CloseOnEsc};
	ImGui::FileBrowser m_saveRigDialog{ImGuiFileBrowserFlags_EnterNewFilename |
									   ImGuiFileBrowserFlags_CreateNewDir |
									   ImGuiFileBrowserFlags_CloseOnEsc};
};

} // namespace rigkit
#endif // RIGMESHEDIT_HAS_IMGUI
