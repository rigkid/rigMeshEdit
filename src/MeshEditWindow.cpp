#include "MeshEditWindow.h"

#include "CProject.h"
#include "CMesh.h"
#include "CSelection.h"
#include "CTransform.h"
#include "FileDialogs.h"
#include "ObjIO.h"
#include "core/RigKitEngine.h"
#include "core/pack/MPack.h"
#include "ecs/MEcs.h"
#include "rigProject.h"
#include <spdlog/spdlog.h>

namespace rigkit {

MeshEditWindow::MeshEditWindow() : IWindow("Mesh Edit") {
	setCategory("Edit");
	m_openDialog.SetTitle("Open OBJ");
	setFileBrowserFilters(m_openDialog, {".obj"});
	m_saveDialog.SetTitle("Save OBJ");
	setFileBrowserFilters(m_saveDialog, {".obj"});
	m_openRigDialog.SetTitle("Open Scene");
	setFileBrowserFilters(m_openRigDialog, {".rig"});
	m_saveRigDialog.SetTitle("Save Scene");
	setFileBrowserFilters(m_saveRigDialog, {".rig"});
}

void MeshEditWindow::clearSelection(MEcs& ecs) {
	auto view = ecs.view<ecs::CSelection>();
	for (auto entity : view) {
		auto& sel = view.get<ecs::CSelection>(entity);
		sel.isSelected = false;
		sel.isMultiSelected = false;
		sel.selectionIndex = -1;
	}
}

void MeshEditWindow::selectOnly(MEcs& ecs, entt::entity entity) {
	clearSelection(ecs);
	if (entity == entt::null) {
		return;
	}
	ecs::CSelection sel;
	sel.isSelected = true;
	sel.selectionIndex = 0;
	if (ecs.hasComponent<ecs::CSelection>(entity)) {
		ecs.getComponent<ecs::CSelection>(entity) = sel;
	} else {
		ecs.addComponent<ecs::CSelection>(entity, sel);
	}
}

void MeshEditWindow::ensureDocument(MEcs& ecs, const std::string& pathHint) {
	for (auto entity : ecs.view<ecs::CProject>()) {
		(void)entity;
		return;
	}
	auto e = ecs.createEntity("document");
	ecs::CProject doc;
	if (!pathHint.empty()) {
		const auto slash = pathHint.find_last_of("/\\");
		doc.title = (slash == std::string::npos) ? pathHint : pathHint.substr(slash + 1);
	} else {
		doc.title = "untitled";
	}
	doc.path = pathHint;
	doc.dirty = true;
	ecs.addComponent<ecs::CProject>(e, doc);
}

void MeshEditWindow::renderContents() {
	auto* engine = getEngine();
	if (!engine) {
		return;
	}
	auto* ecs = engine->getECSManager();
	if (!ecs) {
		return;
	}

	auto* packs = engine->getPackManager();
	std::shared_ptr<rigProject> document;
	if (packs) {
		document = std::dynamic_pointer_cast<rigProject>(packs->getPack("rigProject"));
	}

	if (ImGui::Button("Open OBJ...")) {
		m_openDialog.Open();
	}
	ImGui::SameLine();
	if (ImGui::Button("Save OBJ...")) {
		m_saveDialog.Open();
	}
	ImGui::SameLine();
	if (ImGui::Button("Open Scene...") && document) {
		m_openRigDialog.Open();
	}
	ImGui::SameLine();
	if (ImGui::Button("Save Scene...") && document) {
		m_saveRigDialog.Open();
	}
	if (!document) {
		ImGui::TextDisabled("Scene IO needs rigProject registered.");
	}

	ImGui::Separator();
	ImGui::TextUnformatted("Meshes");
	if (ImGui::BeginChild("mesh_list", ImVec2(0.f, 120.f), true)) {
		auto meshes = ecs->view<ecs::CTransform, ecs::CMesh>();
		int row = 0;
		for (auto entity : meshes) {
			const bool selected =
				ecs->hasComponent<ecs::CSelection>(entity) &&
				(ecs->getComponent<ecs::CSelection>(entity).isSelected ||
				 ecs->getComponent<ecs::CSelection>(entity).isMultiSelected);
			std::string label = ecs->entityName(entity);
			if (label.empty()) {
				label = "mesh_" + std::to_string(row);
			}
			label += "##" + std::to_string(static_cast<uint32_t>(entity));
			if (ImGui::Selectable(label.c_str(), selected)) {
				selectOnly(*ecs, entity);
			}
			++row;
		}
	}
	ImGui::EndChild();

	ImGui::Separator();
	ImGui::TextUnformatted("Gizmo");
	if (ImGui::RadioButton("Translate (W)",
						   m_state.operation == rig::meshEdit::Operation::Translate)) {
		m_state.operation = rig::meshEdit::Operation::Translate;
	}
	ImGui::SameLine();
	if (ImGui::RadioButton("Rotate (E)", m_state.operation == rig::meshEdit::Operation::Rotate)) {
		m_state.operation = rig::meshEdit::Operation::Rotate;
	}
	ImGui::SameLine();
	if (ImGui::RadioButton("Scale (R)", m_state.operation == rig::meshEdit::Operation::Scale)) {
		m_state.operation = rig::meshEdit::Operation::Scale;
	}
	ImGui::Checkbox("Local space", &m_state.localSpace);

	if (ImGui::IsKeyPressed(ImGuiKey_W)) {
		m_state.operation = rig::meshEdit::Operation::Translate;
	}
	if (ImGui::IsKeyPressed(ImGuiKey_E)) {
		m_state.operation = rig::meshEdit::Operation::Rotate;
	}
	if (ImGui::IsKeyPressed(ImGuiKey_R)) {
		m_state.operation = rig::meshEdit::Operation::Scale;
	}

	const int w = engine->getWindowWidth();
	const int h = engine->getWindowHeight();
	if (!rig::meshEdit::drawSelected(*ecs, w, h, m_state)) {
		ImGui::TextDisabled("Select a mesh above (needs active CCamera).");
	}

	m_openDialog.Display();
	if (m_openDialog.HasSelected()) {
		const std::string path = m_openDialog.GetSelected().string();
		m_openDialog.ClearSelected();
		rig::obj::IoResult io;
		auto e = rig::obj::makeMeshFromFile(*ecs, path, {}, "imported", &io);
		if (!io.ok) {
			spdlog::error("[rigMeshEdit] open OBJ: {}", io.error);
		} else {
			selectOnly(*ecs, e);
			spdlog::info("[rigMeshEdit] loaded {}", path);
		}
	}

	m_saveDialog.Display();
	if (m_saveDialog.HasSelected()) {
		std::string path = m_saveDialog.GetSelected().string();
		m_saveDialog.ClearSelected();
		if (path.size() < 4 || path.substr(path.size() - 4) != ".obj") {
			path += ".obj";
		}
		entt::entity sel = entt::null;
		auto view = ecs->view<ecs::CSelection, ecs::CMesh>();
		for (auto entity : view) {
			const auto& s = view.get<ecs::CSelection>(entity);
			if (s.isSelected || s.isMultiSelected) {
				sel = entity;
				break;
			}
		}
		if (sel == entt::null) {
			spdlog::warn("[rigMeshEdit] save OBJ: nothing selected");
		} else {
			const auto r = rig::obj::save(path, ecs->getComponent<ecs::CMesh>(sel));
			if (!r.ok) {
				spdlog::error("[rigMeshEdit] save OBJ: {}", r.error);
			} else {
				spdlog::info("[rigMeshEdit] saved {}", path);
			}
		}
	}

	m_openRigDialog.Display();
	if (document && m_openRigDialog.HasSelected()) {
		const std::string path = m_openRigDialog.GetSelected().string();
		m_openRigDialog.ClearSelected();
		document->requestLoad(path);
		spdlog::info("[rigMeshEdit] queued scene load {}", path);
	}

	m_saveRigDialog.Display();
	if (document && m_saveRigDialog.HasSelected()) {
		std::string path = m_saveRigDialog.GetSelected().string();
		m_saveRigDialog.ClearSelected();
		path = document->documentPath(path);
		ensureDocument(*ecs, path);
		for (auto entity : ecs->view<ecs::CProject>()) {
			ecs->getComponent<ecs::CProject>(entity).path = path;
			ecs->getComponent<ecs::CProject>(entity).dirty = true;
			break;
		}
		document->requestSave(path);
		spdlog::info("[rigMeshEdit] queued scene save {}", path);
	}
}

} // namespace rigkit
