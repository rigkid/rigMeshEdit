#include "ToolShelfWindow.h"

#include <imgui.h>
#include <string>
#include <string_view>

#if __has_include("IconsFontAwesome5.h")
#include "IconsFontAwesome5.h"
#define LP_ICON(x) x " "
#else
#define LP_ICON(x) ""
#endif

#include <spdlog/spdlog.h>
#include "core/RigKitEngine.h"
#include "ecs/MEcs.h"
#include "packs/rigComponent/src/rig.h"
#include "packs/rigImGui/src/EntityPick.h"
#include "packs/rigImGui/src/Mui.h"
#include "CFaceSelection.h"
#include "CMesh.h"
#include "CSelection.h"
#include "CTransform.h"
#include "CVertexSelection.h"
#include "MeshTopo.h"

namespace {

entt::entity firstSelectedMesh(rigkit::MEcs& ecs) {
	auto view = ecs.view<rigkit::ecs::CSelection, rigkit::ecs::CMesh>();
	for (auto e : view) {
		const auto& s = view.get<rigkit::ecs::CSelection>(e);
		if (s.isSelected || s.isMultiSelected) {
			return e;
		}
	}
	return entt::null;
}

} // namespace

ToolShelfWindow::ToolShelfWindow() : ImGuiPanel("Tool Shelf") {
	setCategory("Edit");
}

bool ToolShelfWindow::toolButton(const char* id, const char* label, bool active) {
	ImGui::PushID(id);
	if (active) {
		ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
							  ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
	}
	const bool clicked = ImGui::Button(label, ImVec2(-1.f, 0.f));
	if (active) {
		ImGui::PopStyleColor(2);
	}
	ImGui::PopID();
	return clicked;
}

void ToolShelfWindow::setGizmoOp(rigkit::Mui::GizmoOp op) {
	auto* engine = getEngine();
	if (!engine) {
		return;
	}
	if (auto* mui = dynamic_cast<rigkit::Mui*>(engine->getUiManager())) {
		mui->setGizmoOp(op);
	}
}

void ToolShelfWindow::runFaceOp(const char* name) {
	auto* engine = getEngine();
	if (!engine) {
		return;
	}
	auto* ecs = engine->getECSManager();
	if (!ecs) {
		return;
	}
	const entt::entity meshEntity = firstSelectedMesh(*ecs);
	if (meshEntity == entt::null || !ecs->hasComponent<rigkit::ecs::CMesh>(meshEntity)) {
		spdlog::warn("[Tool Shelf] {}: select a mesh", name);
		return;
	}
	if (!ecs->hasComponent<rigkit::ecs::CFaceSelection>(meshEntity)) {
		ecs->addComponent<rigkit::ecs::CFaceSelection>(meshEntity, rigkit::ecs::CFaceSelection{});
	}
	auto& mesh = ecs->getComponent<rigkit::ecs::CMesh>(meshEntity);
	auto& faceSel = ecs->getComponent<rigkit::ecs::CFaceSelection>(meshEntity);
	if (faceSel.faces.empty()) {
		spdlog::warn("[Tool Shelf] {}: no faces selected (Face mode + click)", name);
		return;
	}

	rig::meshEdit::TopoResult r;
	if (std::string_view(name) == "extrude") {
		r = rig::meshEdit::extrudeFaces(mesh, faceSel.faces, m_extrudeDistance);
	} else if (std::string_view(name) == "inset") {
		r = rig::meshEdit::insetFaces(mesh, faceSel.faces, m_insetAmount);
	} else if (std::string_view(name) == "delete") {
		r = rig::meshEdit::deleteFaces(mesh, faceSel.faces);
	} else if (std::string_view(name) == "subdivide") {
		r = rig::meshEdit::subdivideFaces(mesh, faceSel.faces);
	} else {
		return;
	}
	if (!r.ok) {
		spdlog::error("[Tool Shelf] {}: {}", name, r.error);
		return;
	}
	if (std::string_view(name) == "delete") {
		faceSel.clear();
	} else {
		faceSel.faces = r.newFaces;
	}
	spdlog::info("[Tool Shelf] {} ok ({} face(s))", name, faceSel.faces.size());
}

void ToolShelfWindow::addPrimitive(const char* kind) {
	auto* engine = getEngine();
	if (!engine) {
		return;
	}
	auto* ecs = engine->getECSManager();
	if (!ecs) {
		return;
	}

	++m_addSerial;
	const std::string name = std::string("lp-") + kind + "-" + std::to_string(m_addSerial);
	const auto style = rig::fill(1.f, 1.f, 1.f);
	entt::entity e = entt::null;
	glm::vec3 place{0.f, 0.5f, 0.f};

	if (std::string_view(kind) == "cube") {
		e = rig::makeMeshBox(*ecs, 1.f, style, name);
	} else if (std::string_view(kind) == "plane") {
		place = {0.f, 0.f, 0.f};
		e = rig::makeMesh(*ecs,
						  {{-1.f, 0.f, -1.f}, {1.f, 0.f, -1.f}, {1.f, 0.f, 1.f}, {-1.f, 0.f, 1.f}},
						  {0, 1, 2, 0, 2, 3}, rigkit::ecs::CMesh::Mode::Triangles, style, name);
	} else if (std::string_view(kind) == "triangle") {
		place = {0.f, 0.01f, 0.f};
		e = rig::makeMeshTriangle(*ecs, {-0.8f, 0.f, -0.5f}, {0.8f, 0.f, -0.5f}, {0.f, 0.f, 0.8f},
								  style, name);
	} else if (std::string_view(kind) == "pyramid") {
		place = {0.f, 0.f, 0.f};
		e = rig::makeMesh(*ecs,
						  {{-0.7f, 0.f, -0.7f},
						   {0.7f, 0.f, -0.7f},
						   {0.7f, 0.f, 0.7f},
						   {-0.7f, 0.f, 0.7f},
						   {0.f, 1.1f, 0.f}},
						  {0, 1, 4, 1, 2, 4, 2, 3, 4, 3, 0, 4, 0, 3, 2, 0, 2, 1},
						  rigkit::ecs::CMesh::Mode::Triangles, style, name);
	} else if (std::string_view(kind) == "octahedron") {
		place = {0.f, 0.7f, 0.f};
		e = rig::makeMesh(*ecs,
						  {{1.f, 0.f, 0.f},
						   {-1.f, 0.f, 0.f},
						   {0.f, 1.f, 0.f},
						   {0.f, -1.f, 0.f},
						   {0.f, 0.f, 1.f},
						   {0.f, 0.f, -1.f}},
						  {0, 2, 4, 4, 2, 1, 1, 2, 5, 5, 2, 0, 0, 4, 3, 4, 1, 3, 1, 5, 3, 5, 0, 3},
						  rigkit::ecs::CMesh::Mode::Triangles, style, name);
	} else {
		spdlog::warn("[Tool Shelf] unknown primitive '{}'", kind);
		return;
	}

	if (e == entt::null || !ecs->hasComponent<rigkit::ecs::CTransform>(e)) {
		spdlog::error("[Tool Shelf] add {} failed", kind);
		return;
	}
	ecs->getComponent<rigkit::ecs::CTransform>(e).position = place;
	if (ecs->hasComponent<rigkit::ecs::CFaceSelection>(e)) {
		ecs->getComponent<rigkit::ecs::CFaceSelection>(e).clear();
	} else {
		ecs->addComponent<rigkit::ecs::CFaceSelection>(e, {});
	}
	if (ecs->hasComponent<rigkit::ecs::CVertexSelection>(e)) {
		ecs->getComponent<rigkit::ecs::CVertexSelection>(e).clear();
	} else {
		ecs->addComponent<rigkit::ecs::CVertexSelection>(e, {});
	}
	rigkit::selectEntityOnly(*ecs, e);
	if (m_editMode) {
		*m_editMode = MeshEditMode::Object;
	}
	spdlog::info("[Tool Shelf] added {}", name);
}

void ToolShelfWindow::renderContents() {
	auto* engine = getEngine();
	if (!engine) {
		return;
	}
	auto* mui = dynamic_cast<rigkit::Mui*>(engine->getUiManager());
	const auto op = mui ? mui->gizmoOp() : rigkit::Mui::GizmoOp::Select;
	const MeshEditMode mode = m_editMode ? *m_editMode : MeshEditMode::Object;

	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4.f, 6.f));
	ImGui::TextUnformatted("Add");
	if (toolButton("add-cube", LP_ICON(ICON_FA_CUBE) "Cube", false)) {
		addPrimitive("cube");
	}
	if (toolButton("add-plane", LP_ICON(ICON_FA_SQUARE) "Plane", false)) {
		addPrimitive("plane");
	}
	if (toolButton("add-tri", LP_ICON(ICON_FA_PLAY) "Triangle", false)) {
		addPrimitive("triangle");
	}
	if (toolButton("add-pyr", LP_ICON(ICON_FA_MOUNTAIN) "Pyramid", false)) {
		addPrimitive("pyramid");
	}
	if (toolButton("add-oct", LP_ICON(ICON_FA_GEM) "Octahedron", false)) {
		addPrimitive("octahedron");
	}

	ImGui::Spacing();
	ImGui::Separator();
	ImGui::Spacing();
	ImGui::TextUnformatted("Mode");
	if (toolButton("object", LP_ICON(ICON_FA_CUBE) "Object", mode == MeshEditMode::Object)) {
		if (m_editMode) {
			*m_editMode = MeshEditMode::Object;
		}
	}
	if (toolButton("vertex", LP_ICON(ICON_FA_CIRCLE) "Vertex", mode == MeshEditMode::Vertex)) {
		if (m_editMode) {
			*m_editMode = MeshEditMode::Vertex;
		}
	}
	if (toolButton("face", LP_ICON(ICON_FA_DRAW_POLYGON) "Face", mode == MeshEditMode::Face)) {
		if (m_editMode) {
			*m_editMode = MeshEditMode::Face;
		}
	}

	ImGui::Spacing();
	ImGui::Separator();
	ImGui::Spacing();
	ImGui::TextUnformatted("Tool");
	if (toolButton("select", LP_ICON(ICON_FA_MOUSE_POINTER) "Select",
				   op == rigkit::Mui::GizmoOp::Select)) {
		setGizmoOp(rigkit::Mui::GizmoOp::Select);
	}
	if (toolButton("move", LP_ICON(ICON_FA_ARROWS_ALT) "Move",
				   op == rigkit::Mui::GizmoOp::Translate)) {
		setGizmoOp(rigkit::Mui::GizmoOp::Translate);
	}
	if (toolButton("rotate", LP_ICON(ICON_FA_SYNC) "Rotate", op == rigkit::Mui::GizmoOp::Rotate)) {
		setGizmoOp(rigkit::Mui::GizmoOp::Rotate);
	}
	if (toolButton("scale", LP_ICON(ICON_FA_EXPAND) "Scale", op == rigkit::Mui::GizmoOp::Scale)) {
		setGizmoOp(rigkit::Mui::GizmoOp::Scale);
	}

	if (mode == MeshEditMode::Face) {
		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();
		ImGui::TextUnformatted("Face");
		ImGui::SetNextItemWidth(-1.f);
		ImGui::SliderFloat("##ext", &m_extrudeDistance, 0.01f, 2.0f, "Ext %.2f");
		if (toolButton("extrude", LP_ICON(ICON_FA_EXTERNAL_LINK_ALT) "Extrude", false)) {
			runFaceOp("extrude");
		}
		ImGui::SetNextItemWidth(-1.f);
		ImGui::SliderFloat("##ins", &m_insetAmount, 0.01f, 0.9f, "Ins %.2f");
		if (toolButton("inset", LP_ICON(ICON_FA_COMPRESS_ARROWS_ALT) "Inset", false)) {
			runFaceOp("inset");
		}
		if (toolButton("subdiv", LP_ICON(ICON_FA_TH) "Subdivide", false)) {
			runFaceOp("subdivide");
		}
		if (toolButton("delete", LP_ICON(ICON_FA_TRASH) "Delete", false)) {
			runFaceOp("delete");
		}
	}

	ImGui::Spacing();
	ImGui::Separator();
	ImGui::Spacing();
	ImGui::TextDisabled("Tab cycles mode");
	ImGui::TextDisabled("V W E R tools");
	ImGui::TextDisabled("MMB orbit");
	ImGui::TextDisabled("Shift+MMB pan");
	ImGui::TextDisabled("Wheel zoom");
	ImGui::TextDisabled("Space auto-orbit");
	ImGui::PopStyleVar();
}
