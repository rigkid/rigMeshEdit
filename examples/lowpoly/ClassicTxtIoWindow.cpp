#include "ClassicTxtIoWindow.h"

#include "core/RigKitEngine.h"
#include "core/util/AppPaths.h"
#include "ecs/MEcs.h"
#include "packs/rigComponent/src/rig.h"
#include "packs/rigImGui/src/FileDialogs.h"
#include "CIndexedAtlas.h"
#include "ClassicTxt.h"
#include "CMesh.h"
#include "CSelection.h"
#include "CTransform.h"

#include <filesystem>
#include <spdlog/spdlog.h>

ClassicTxtIoWindow::ClassicTxtIoWindow() : ImGuiPanel("Classic .txt") {
	setCategory("IO");
	m_open.SetTitle("Open classic .txt");
	rigkit::setFileBrowserFilters(m_open, {".txt"});
	m_save.SetTitle("Save classic .txt");
	rigkit::setFileBrowserFilters(m_save, {".txt"});
}

void ClassicTxtIoWindow::destroyImported() {
	auto* engine = getEngine();
	if (!engine) {
		return;
	}
	auto* ecs = engine->getECSManager();
	if (!ecs) {
		return;
	}
	for (auto e : m_imported) {
		if (e != entt::null && ecs->registry().valid(e)) {
			ecs->destroyEntity(e);
		}
	}
	m_imported.clear();
}

void ClassicTxtIoWindow::importTxt(const std::string& path) {
	auto* engine = getEngine();
	if (!engine) {
		return;
	}
	auto* ecs = engine->getECSManager();
	if (!ecs) {
		return;
	}

	classic_txt::Model model;
	const auto io = classic_txt::load(path, model);
	if (!io.ok) {
		spdlog::error("[classic .txt] load: {}", io.error);
		return;
	}
	if (!io.warning.empty()) {
		spdlog::warn("[classic .txt] load: {}", io.warning);
	}

	destroyImported();

	rigkit::ecs::CIndexedAtlas* atlas = nullptr;
	auto atlases = ecs->view<rigkit::ecs::CIndexedAtlas>();
	for (auto a : atlases) {
		atlas = &atlases.get<rigkit::ecs::CIndexedAtlas>(a);
		break;
	}
	if (atlas) {
		classic_txt::applyTexture(model, *atlas);
	}

	m_imported = classic_txt::spawnModelEntities(*ecs, model, rig::fill(1, 1, 1));
	if (!m_imported.empty()) {
		const auto first = m_imported.front();
		rigkit::ecs::CSelection sel;
		sel.isSelected = true;
		if (ecs->hasComponent<rigkit::ecs::CSelection>(first)) {
			ecs->getComponent<rigkit::ecs::CSelection>(first) = sel;
		} else {
			ecs->addComponent<rigkit::ecs::CSelection>(first, sel);
		}
	}
	spdlog::info("[classic .txt] loaded '{}' ({} mesh(es))", model.name, model.meshes.size());
}

void ClassicTxtIoWindow::exportTxt(const std::string& path) {
	auto* engine = getEngine();
	if (!engine) {
		return;
	}
	auto* ecs = engine->getECSManager();
	if (!ecs) {
		return;
	}

	classic_txt::Model model;
	model.name = std::filesystem::path(path).stem().string();
	if (model.name.empty()) {
		model.name = "export";
	}

	int atlasW = 128;
	int atlasH = 120;
	auto atlases = ecs->view<rigkit::ecs::CIndexedAtlas>();
	for (auto a : atlases) {
		const auto& atlas = atlases.get<rigkit::ecs::CIndexedAtlas>(a);
		atlasW = atlas.width;
		atlasH = atlas.height;
		model.texture.assign(static_cast<size_t>(128 * 120), 0);
		const int copyH = std::min(atlas.height, 120);
		const int copyW = std::min(atlas.width, 128);
		for (int y = 0; y < copyH; ++y) {
			for (int x = 0; x < copyW; ++x) {
				model.texture[static_cast<size_t>(y * 128 + x)] =
					atlas.indices[static_cast<size_t>(y * atlas.width + x)] & 15;
			}
		}
		model.texW = 128;
		model.texH = 120;
		break;
	}

	std::vector<entt::entity> targets;
	auto meshes = ecs->view<rigkit::ecs::CTransform, rigkit::ecs::CMesh>();
	for (auto entity : meshes) {
		const auto& mesh = meshes.get<rigkit::ecs::CMesh>(entity);
		if (mesh.mode != rigkit::ecs::CMesh::Mode::Triangles) {
			continue;
		}
		const std::string name = ecs->entityName(entity);
		if (name == "lp-grid") {
			continue;
		}
		const bool selected = ecs->hasComponent<rigkit::ecs::CSelection>(entity) &&
							  (ecs->getComponent<rigkit::ecs::CSelection>(entity).isSelected ||
							   ecs->getComponent<rigkit::ecs::CSelection>(entity).isMultiSelected);
		if (selected) {
			targets.push_back(entity);
		}
	}
	if (targets.empty()) {
		// Fall back to last import; else all non-grid triangle meshes.
		if (!m_imported.empty()) {
			targets = m_imported;
		} else {
			for (auto entity : meshes) {
				const auto& mesh = meshes.get<rigkit::ecs::CMesh>(entity);
				if (mesh.mode != rigkit::ecs::CMesh::Mode::Triangles) {
					continue;
				}
				if (ecs->entityName(entity) == "lp-grid") {
					continue;
				}
				targets.push_back(entity);
			}
		}
	}

	for (auto entity : targets) {
		if (!ecs->registry().valid(entity) || !ecs->hasComponent<rigkit::ecs::CMesh>(entity)) {
			continue;
		}
		std::string name = ecs->entityName(entity);
		classic_txt::Mesh pm;
		classic_txt::fromCMesh(ecs->getComponent<rigkit::ecs::CMesh>(entity),
							   ecs->getComponent<rigkit::ecs::CTransform>(entity), name, atlasW,
							   atlasH, pm);
		if (!pm.faces.empty()) {
			model.meshes.push_back(std::move(pm));
		}
	}

	if (model.meshes.empty()) {
		spdlog::warn("[classic .txt] nothing to export (select a mesh, or load a .txt first)");
		return;
	}
	const auto io = classic_txt::save(path, model);
	if (!io.ok) {
		spdlog::error("[classic .txt] save: {}", io.error);
		return;
	}
	spdlog::info("[classic .txt] saved '{}' ({} mesh(es))", path, model.meshes.size());
}

void ClassicTxtIoWindow::renderContents() {
	ImGui::TextWrapped(
		"Classic project .txt files (header + meshes + hex texture). Sample: data/demo.txt");
	if (ImGui::Button("Open .txt...")) {
		m_open.Open();
	}
	ImGui::SameLine();
	if (ImGui::Button("Save .txt...")) {
		m_save.Open();
	}
	ImGui::SameLine();
	if (ImGui::Button("Load demo.txt")) {
		const auto p = std::filesystem::path(AppPaths::getDataDir()) / "demo.txt";
		importTxt(p.string());
	}
	ImGui::Separator();
	if (m_orbitSpeed) {
		ImGui::Text("Graph drives");
		ImGui::Text("  orbit speed: %.3f rad/s", *m_orbitSpeed);
	}
	ImGui::Separator();
	ImGui::TextUnformatted("Viewport");
	ImGui::TextWrapped(
		"Empty center = 3D GL bed. Tool Shelf (left) sets Object/Face + transform tools.");
	ImGui::Separator();
	ImGui::TextUnformatted("Select");
	ImGui::BulletText("Object mode: click = mesh (gizmo / Properties)");
	ImGui::BulletText("Vertex mode (Tab): click = verts (cyan crosses)");
	ImGui::BulletText("Face mode (Tab): click = faces");
	ImGui::BulletText("Ctrl+click = multi; Texture Paint Face = paint");
	ImGui::TextDisabled("MMB orbit · Shift+MMB pan · Wheel zoom · Space auto-orbit");
	ImGui::TextDisabled("V/W/E/R = Select/Move/Rotate/Scale");
	ImGui::TextDisabled("Refs: key-light Color (camera = MMB).");
	ImGui::TextDisabled("Save exports selection, else last import, else all meshes.");

	m_open.Display();
	m_save.Display();
	if (m_open.HasSelected()) {
		importTxt(m_open.GetSelected().string());
		m_open.ClearSelected();
	}
	if (m_save.HasSelected()) {
		exportTxt(m_save.GetSelected().string());
		m_save.ClearSelected();
	}
}
