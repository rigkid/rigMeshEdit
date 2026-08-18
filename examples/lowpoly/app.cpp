#include "app.h"

#include "ClassicTxtIoWindow.h"
#include "ToolShelfWindow.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <vector>

#include "rendering/U_gladGlfw.h"
#include <imgui.h>
#include <imgui_internal.h>
#include "core/IMui.h"
#include "core/RigKitEngine.h"
#include "core/pack/MPack.h"
#include "core/util/AppPaths.h"
#include "packs/rigComponent/src/CCamera.h"
#include "packs/rigComponent/src/CDrawStyle.h"
#include "packs/rigComponent/src/CDriveHint.h"
#include "packs/rigComponent/src/CFaceSelection.h"
#include "packs/rigComponent/src/CIndexedAtlas.h"
#include "packs/rigComponent/src/CLight.h"
#include "packs/rigComponent/src/CMesh.h"
#include "packs/rigComponent/src/COrbitDrive.h"
#include "packs/rigComponent/src/CSelection.h"
#include "packs/rigComponent/src/CTransform.h"
#include "packs/rigComponent/src/CVertexSelection.h"
#include "packs/rigComponent/src/MeshFaces.h"
#include "packs/rigComponent/src/rig.h"
#include "packs/rigComponent/src/rigComponent.h"
#include "packs/rigImGui/src/EntityPick.h"
#include "packs/rigImGui/src/ImGuiStyleKit.h"
#include "packs/rigImGui/src/MWindow.h"
#include "packs/rigImGui/src/Mui.h"
#include "packs/rigImGui/src/SceneWindow.h"
#include "packs/rigImGui/src/rigImGui.h"
#include "packs/rigMeshEdit/src/MeshGizmo.h"
#include "packs/rigMeshEdit/src/MeshPick.h"
#include "packs/rigMeshEdit/src/TexturePaintWindow.h"
#include "packs/rigMeshEdit/src/rigMeshEdit.h"
#include "packs/rigNodeComponent/src/NodeCatalog.h"
#include "packs/rigNodeComponent/src/NodeGraph.h"
#include "packs/rigNodeComponent/src/rigNodeComponent.h"
#include "packs/rigNodeEditor/src/rigNodeEditor.h"
#include "packs/rigObj/src/ObjIO.h"
#include "packs/rigObj/src/rigObj.h"
#include "packs/rigProject/src/CProject.h"
#include "packs/rigRender3D/src/rigRender3D.h"
#include "packs/rigSystems/src/rigSystems.h"

namespace {

constexpr int kAtlas = 128;
constexpr int kTile = 16;

struct MeshBuild {
	std::vector<glm::vec3> positions;
	std::vector<uint32_t> indices;
	std::vector<uint8_t> facePalette;
	std::vector<glm::vec2> texcoords;
	int nextTile = 0;

	void fillTile(rigkit::ecs::CIndexedAtlas& atlas, int tileIndex, uint8_t paletteIndex) {
		const int tilesPerRow = kAtlas / kTile;
		const int tx = tileIndex % tilesPerRow;
		const int ty = tileIndex / tilesPerRow;
		for (int y = 0; y < kTile; ++y) {
			for (int x = 0; x < kTile; ++x) {
				atlas.stamp(tx * kTile + x, ty * kTile + y, paletteIndex, 0);
			}
		}
	}

	void quad(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d,
			  uint8_t paletteIndex, rigkit::ecs::CIndexedAtlas& atlas) {
		const int tileIndex = nextTile++;
		const int tilesPerRow = kAtlas / kTile;
		const int tx = tileIndex % tilesPerRow;
		const int ty = tileIndex / tilesPerRow;
		const float u0 = static_cast<float>(tx * kTile) / static_cast<float>(kAtlas);
		const float v0 = static_cast<float>(ty * kTile) / static_cast<float>(kAtlas);
		const float u1 = static_cast<float>((tx + 1) * kTile) / static_cast<float>(kAtlas);
		const float v1 = static_cast<float>((ty + 1) * kTile) / static_cast<float>(kAtlas);

		const uint32_t base = static_cast<uint32_t>(positions.size());
		positions.push_back(a);
		positions.push_back(b);
		positions.push_back(c);
		positions.push_back(d);
		texcoords.push_back({u0, v0});
		texcoords.push_back({u1, v0});
		texcoords.push_back({u1, v1});
		texcoords.push_back({u0, v1});
		indices.push_back(base + 0);
		indices.push_back(base + 1);
		indices.push_back(base + 2);
		indices.push_back(base + 0);
		indices.push_back(base + 2);
		indices.push_back(base + 3);
		facePalette.push_back(paletteIndex);
		facePalette.push_back(paletteIndex);
		fillTile(atlas, tileIndex, paletteIndex);
	}

	void box(float x0, float y0, float z0, float x1, float y1, float z1, uint8_t paletteIndex,
			 rigkit::ecs::CIndexedAtlas& atlas) {
		const glm::vec3 p000{x0, y0, z0};
		const glm::vec3 p100{x1, y0, z0};
		const glm::vec3 p110{x1, y1, z0};
		const glm::vec3 p010{x0, y1, z0};
		const glm::vec3 p001{x0, y0, z1};
		const glm::vec3 p101{x1, y0, z1};
		const glm::vec3 p111{x1, y1, z1};
		const glm::vec3 p011{x0, y1, z1};
		quad(p000, p010, p110, p100, paletteIndex, atlas);
		quad(p001, p101, p111, p011, paletteIndex, atlas);
		quad(p000, p100, p101, p001, paletteIndex, atlas);
		quad(p010, p011, p111, p110, paletteIndex, atlas);
		quad(p000, p001, p011, p010, paletteIndex, atlas);
		quad(p100, p110, p111, p101, paletteIndex, atlas);
	}
};

void buildGrid(rigkit::MEcs& ecs) {
	std::vector<glm::vec3> positions;
	std::vector<uint32_t> indices;
	const int half = 6;
	uint32_t v = 0;
	for (int i = -half; i <= half; ++i) {
		const float t = static_cast<float>(i);
		positions.push_back({t, 0.f, static_cast<float>(-half)});
		positions.push_back({t, 0.f, static_cast<float>(half)});
		indices.push_back(v++);
		indices.push_back(v++);
		positions.push_back({static_cast<float>(-half), 0.f, t});
		positions.push_back({static_cast<float>(half), 0.f, t});
		indices.push_back(v++);
		indices.push_back(v++);
	}
	(void)rig::makeMesh(ecs, std::move(positions), std::move(indices),
						rigkit::ecs::CMesh::Mode::Lines, rig::fill(0.38f, 0.40f, 0.44f), "lp-grid");
}

entt::entity buildTruck(rigkit::MEcs& ecs, rigkit::ecs::CIndexedAtlas& atlas) {
	MeshBuild b;
	b.box(-1.1f, 0.15f, -0.55f, 1.1f, 0.75f, 0.55f, 8, atlas);
	b.box(0.15f, 0.75f, -0.5f, 1.05f, 1.35f, 0.5f, 12, atlas);
	b.box(1.02f, 0.85f, -0.38f, 1.08f, 1.22f, 0.38f, 1, atlas);
	b.box(-1.05f, 0.75f, -0.48f, 0.1f, 0.95f, 0.48f, 5, atlas);
	b.box(-0.75f, 0.0f, -0.72f, -0.35f, 0.35f, -0.52f, 0, atlas);
	b.box(-0.75f, 0.0f, 0.52f, -0.35f, 0.35f, 0.72f, 0, atlas);
	b.box(0.45f, 0.0f, -0.72f, 0.85f, 0.35f, -0.52f, 0, atlas);
	b.box(0.45f, 0.0f, 0.52f, 0.85f, 0.35f, 0.72f, 0, atlas);
	b.box(1.1f, 0.25f, -0.4f, 1.22f, 0.45f, -0.15f, 10, atlas);
	b.box(1.1f, 0.25f, 0.15f, 1.22f, 0.45f, 0.4f, 10, atlas);

	auto e = rig::makeMesh(ecs, std::move(b.positions), std::move(b.indices),
						   rigkit::ecs::CMesh::Mode::Triangles, rig::fill(1, 1, 1), "lp-truck");
	auto& mesh = ecs.getComponent<rigkit::ecs::CMesh>(e);
	mesh.facePalette = std::move(b.facePalette);
	mesh.texcoords = std::move(b.texcoords);
	return e;
}

} // namespace

void LowPolyApp::resolveCamera() {
	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		m_camera = entt::null;
		return;
	}
	auto cameras = ecs->view<rigkit::ecs::CTransform, rigkit::ecs::CCamera>();
	for (auto entity : cameras) {
		if (cameras.get<rigkit::ecs::CCamera>(entity).active) {
			m_camera = entity;
			return;
		}
	}
	m_camera = entt::null;
}

void LowPolyApp::seedOrbitGraph() {
	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		return;
	}
	m_graph = rig::node::makeGraph(*ecs, "lp-drive");
	auto& graph = ecs->getComponent<rigkit::ecs::CNodeGraph>(m_graph);

	// Color → key-light Color R/G/B (MMB owns camera framing; no Radius/Height/Speed drive).
	const uint32_t col = rig::node::spawnCatalogNode(graph, "color.value", {40.f, 40.f});
	const uint32_t gainLfo = rig::node::spawnCatalogNode(graph, "mod.lfo", {40.f, 140.f});
	const uint32_t bright = rig::node::spawnCatalogNode(graph, "color.brightness", {300.f, 60.f});
	const uint32_t colRef = rig::node::spawnCatalogNode(graph, "ref.color", {500.f, 60.f});
	if (auto* n = graph.findNode(colRef)) {
		rig::node::setParamString(*n, "entity", "key-light");
		n->title = "key-light";
	}
	if (auto* n = graph.findNode(col)) {
		rig::node::setParamFloat(*n, "r", 1.0f);
		rig::node::setParamFloat(*n, "g", 0.86f);
		rig::node::setParamFloat(*n, "b", 0.72f);
		rig::node::setParamFloat(*n, "a", 1.0f);
	}
	if (auto* n = graph.findNode(gainLfo)) {
		rig::node::setParamFloat(*n, "freq", 0.2f);
		rig::node::setParamFloat(*n, "amp", 0.25f);
		rig::node::setParamFloat(*n, "offset", 1.0f);
	}
	rig::node::tryLinkByName(graph, col, "out", bright, "in");
	rig::node::tryLinkByName(graph, gainLfo, "out", bright, "gain");
	rig::node::tryLinkByName(graph, bright, "out", colRef, "in");

	spdlog::info("[lowpoly] drive graph: ref → key-light color");
}

void LowPolyApp::syncEditorChrome() {
	auto* ui = m_engine ? m_engine->getUiManager() : nullptr;
	auto* mui = dynamic_cast<rigkit::Mui*>(ui);
	if (!mui) {
		return;
	}
	mui->statusBar().setLeft(
		m_editMode == MeshEditMode::Face
			? "Face Mode"
			: (m_editMode == MeshEditMode::Vertex ? "Vertex Mode" : "Object Mode"));
}

void LowPolyApp::setup() {
	spdlog::info("Low Poly Editor — .rig / .txt; Tab = Object/Face; Space = orbit");
	// Blender-like stage clear (cool charcoal, not purple).
	m_engine->setClearColor(0.10f, 0.11f, 0.13f, 1.0f);

	auto* packs = m_engine->getPackManager();
	if (!packs) {
		return;
	}
	packs->registerPack<rigkit::rigComponent>();
	packs->registerPack<rigkit::rigSystems>();
	packs->registerPack<rigkit::rigProject>();
	packs->registerPack<rigkit::rigRender3D>();
	packs->registerPack<rigkit::rigObj>();
	packs->registerPack<rigkit::rigImGui>();
	packs->registerPack<rigkit::rigMeshEdit>();
	packs->registerPack<rigkit::rigNodeComponent>();
	packs->registerPack<rigkit::rigNodeEditor>();
	packs->initAll();
	packs->setupAll();

	m_document = packs->getPack<rigkit::rigProject>();
	if (!m_document) {
		return;
	}

	if (auto* ui = m_engine->getUiManager()) {
		if (auto* mui = dynamic_cast<rigkit::Mui*>(ui)) {
			mui->setImGuiTheme(rigkit::ImGuiTheme::Dark);
			mui->uiPrefs().showStatusBar = true;
			mui->uiPrefs().fontSize = 15.f;
			mui->reloadFonts();
			mui->setAboutIntro(
				"Low Poly Editor — palette mesh authoring on RigKit.\n"
				"Object/Vertex/Face modes, Mesh Edit, Texture Paint, nodes, .rig + classic .txt.");
			mui->setGizmoOp(rigkit::IMui::GizmoOp::Translate);
			// 3D present draws to the GL bed; central dock must show through.
			mui->setDockPassthroughCentral(true);

			// Curated editor panels — not the full sketch host set.
			mui->addHostPanel(rigkit::HostPanel::Properties);
			mui->addHostPanel(rigkit::HostPanel::Log);
			mui->addHostPanel(rigkit::HostPanel::Theme);
			mui->addHostPanel(rigkit::HostPanel::Shortcuts);

			if (auto* wm = ui->getWindowManager()) {
				auto outliner = wm->createWindow<rigkit::SceneWindow>("Outliner");
				if (outliner) {
					outliner->setVisible(true);
				}
				auto tools = wm->createWindow<ToolShelfWindow>();
				if (tools) {
					tools->setEditModePtr(&m_editMode);
					tools->setVisible(true);
					mui->registerAppSubmenu("Add", [tools] {
						if (ImGui::MenuItem("Cube")) {
							tools->addPrimitive("cube");
						}
						if (ImGui::MenuItem("Plane")) {
							tools->addPrimitive("plane");
						}
						if (ImGui::MenuItem("Triangle")) {
							tools->addPrimitive("triangle");
						}
						if (ImGui::MenuItem("Pyramid")) {
							tools->addPrimitive("pyramid");
						}
						if (ImGui::MenuItem("Octahedron")) {
							tools->addPrimitive("octahedron");
						}
					});
				}
				auto classic = wm->createWindow<ClassicTxtIoWindow>();
				if (classic) {
					classic->setOrbitSpeedPtr(&m_orbitSpeed);
				}
				wm->showWindow("Classic .txt");
				wm->showWindow("Mesh Edit");
				wm->showWindow("Texture Paint");
				wm->showWindow("Node Editor");
				wm->hideWindow("Theme");
				wm->hideWindow("Shortcuts");
				wm->hideWindow("Viewport"); // 2D texture panel — not the 3D bed
			}

			mui->setDockLayoutBuilder([mui](ImGuiID dockspaceId) {
				ImGuiDockNode* node = ImGui::DockBuilderGetNode(dockspaceId);
				if (!node) {
					return;
				}
				if (node->IsSplitNode()) {
					mui->setDockLayoutBuilder(nullptr);
					return;
				}

				const ImGuiViewport* vp = ImGui::GetMainViewport();
				ImGui::DockBuilderRemoveNode(dockspaceId);
				ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
				ImGui::DockBuilderSetNodeSize(dockspaceId, vp->WorkSize);

				// Blender-ish: Tool Shelf | Outliner | 3D bed | Properties ; bottom editors.
				ImGuiID tools = 0, left = 0, center = 0, right = 0, bottom = 0, rightTop = 0;
				ImGui::DockBuilderSplitNode(dockspaceId, ImGuiDir_Left, 0.09f, &tools, &center);
				ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.20f, &left, &center);
				ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.26f, &right, &center);
				ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.26f, &bottom, &center);
				ImGui::DockBuilderSplitNode(right, ImGuiDir_Down, 0.42f, &right, &rightTop);

				ImGui::DockBuilderDockWindow("Tool Shelf", tools);
				ImGui::DockBuilderDockWindow("Outliner", left);
				ImGui::DockBuilderDockWindow("Properties", rightTop);
				ImGui::DockBuilderDockWindow("Mesh Edit", rightTop);
				ImGui::DockBuilderDockWindow("Texture Paint", right);
				ImGui::DockBuilderDockWindow("Node Editor", bottom);
				ImGui::DockBuilderDockWindow("Classic .txt", bottom);
				ImGui::DockBuilderDockWindow("Log", bottom);
				// Leave `center` empty — that is the 3D GL bed.
				ImGui::DockBuilderFinish(dockspaceId);
				mui->setDockLayoutBuilder(nullptr);
			});

			mui->setGizmoDrawer(
				[this](float x, float y, float w, float h, rigkit::IMui::GizmoOp op) {
					if (!m_engine || !m_engine->getECSManager()) {
						return;
					}
					if (op == rigkit::IMui::GizmoOp::Select) {
						return;
					}
					rig::meshEdit::GizmoState state;
					switch (op) {
					case rigkit::IMui::GizmoOp::Rotate:
						state.operation = rig::meshEdit::Operation::Rotate;
						break;
					case rigkit::IMui::GizmoOp::Scale:
						state.operation = rig::meshEdit::Operation::Scale;
						break;
					case rigkit::IMui::GizmoOp::Translate:
					default:
						state.operation = rig::meshEdit::Operation::Translate;
						break;
					}
					rig::meshEdit::drawSelected(*m_engine->getECSManager(), x, y, w, h, state);
				});
			mui->statusBar().setSlot({"tool",
									  [mui] {
										  switch (mui->gizmoOp()) {
										  case rigkit::IMui::GizmoOp::Translate:
											  return std::string("Move");
										  case rigkit::IMui::GizmoOp::Rotate:
											  return std::string("Rotate");
										  case rigkit::IMui::GizmoOp::Scale:
											  return std::string("Scale");
										  case rigkit::IMui::GizmoOp::Select:
										  default:
											  return std::string("Select");
										  }
									  },
									  90.f});
			mui->statusBar().setSlot(
				{"orbit", [this] { return m_orbit ? "Orbit On" : "Orbit Off"; }, 90.f});
			mui->statusBar().setSlot(
				{"hint", [] { return std::string("MMB orbit · Wheel zoom · Tab mode"); }, 0.f});
			mui->setMenuBarRightStatus([this] {
				switch (m_editMode) {
				case MeshEditMode::Vertex:
					return std::string("Low Poly Editor — Vertex");
				case MeshEditMode::Face:
					return std::string("Low Poly Editor — Face");
				case MeshEditMode::Object:
				default:
					return std::string("Low Poly Editor — Object");
				}
			});
			syncEditorChrome();
		}
	}

	m_docPath =
		m_document->documentPath(AppPaths::joinPath(AppPaths::getDataDir(), "lowpoly_scene"));

	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		return;
	}

	{
		auto docEntity = ecs->createEntity("document");
		rigkit::ecs::CProject doc;
		doc.title = "Low Poly Editor";
		doc.path = m_docPath;
		doc.dirty = true;
		ecs->addComponent<rigkit::ecs::CProject>(docEntity, doc);
	}

	m_camera = rig::makeCamera(*ecs, {0.0f, 2.2f, 5.5f}, true, "camera");
	auto& cam = ecs->getComponent<rigkit::ecs::CCamera>(m_camera);
	cam.fovYDegrees = 40.0f;
	// Full-res editor present (0 = viewport). Classic .txt atlas stays 128-wide.
	cam.presentWidth = 0;
	cam.presentHeight = 0;
	{
		rigkit::ecs::COrbitDrive orbit;
		orbit.speed = 0.35f;
		orbit.radius = 5.6f;
		orbit.pitch = 0.36f;
		orbit.target = {0.0f, 0.5f, 0.0f};
		orbit.height = orbit.radius * std::sin(orbit.pitch);
		const float cp = std::cos(orbit.pitch);
		const float sp = std::sin(orbit.pitch);
		const glm::vec3 eye = orbit.target + glm::vec3{0.f, sp * orbit.radius, cp * orbit.radius};
		rig::lookAt(ecs->getComponent<rigkit::ecs::CTransform>(m_camera), eye, orbit.target);
		ecs->addComponent<rigkit::ecs::COrbitDrive>(m_camera, orbit);
		rigkit::ecs::CDriveHint hint;
		hint.label = "OrbitDrive: MMB orbit / Shift+MMB pan / wheel zoom";
		ecs->addComponent<rigkit::ecs::CDriveHint>(m_camera, hint);
	}

	m_light = rig::makeLight(*ecs, {0.0f, 0.0f, 0.0f}, rigkit::ecs::CLight::Type::Directional,
							 "key-light");
	auto& lightXf = ecs->getComponent<rigkit::ecs::CTransform>(m_light);
	lightXf.setEulerRadians({-0.85f, 0.55f, 0.0f});
	auto& lightData = ecs->getComponent<rigkit::ecs::CLight>(m_light);
	lightData.banded = true;
	lightData.bands = 4;
	lightData.dither = true;
	lightData.ambient = 0.45f;
	lightData.intensity = 1.15f;
	lightData.colorR = 1.0f;
	lightData.colorG = 0.96f;
	lightData.colorB = 0.9f;
	{
		rigkit::ecs::CDriveHint hint;
		hint.label = "Color Ref → Color R/G/B";
		ecs->addComponent<rigkit::ecs::CDriveHint>(m_light, hint);
	}

	rig::makePalette(*ecs, rigkit::ecs::CPalette::default16(), "lp-palette");
	auto atlasEntity = rig::makeIndexedAtlas(*ecs, kAtlas, kAtlas, 0, "lp-atlas");
	auto& atlas = ecs->getComponent<rigkit::ecs::CIndexedAtlas>(atlasEntity);

	buildGrid(*ecs);
	m_model = buildTruck(*ecs, atlas);
	{
		rigkit::ecs::CSelection sel;
		sel.isSelected = true;
		ecs->addComponent<rigkit::ecs::CSelection>(m_model, sel);
	}

	const auto cubePath = std::filesystem::path(AppPaths::getDataDir()) / "cube.obj";
	rig::obj::IoResult io;
	auto cube = rig::obj::makeMeshFromFile(*ecs, cubePath.string(), rig::fill(0.f, 0.89f, 0.21f),
										   "lp-cube", &io);
	if (io.ok && cube != entt::null) {
		auto& xf = ecs->getComponent<rigkit::ecs::CTransform>(cube);
		xf.position = {2.4f, 0.5f, 0.0f};
		xf.scale = {0.7f, 0.7f, 0.7f};
		ecs->getComponent<rigkit::ecs::CMesh>(cube).texcoords.clear();
	} else {
		spdlog::warn("[lowpoly] OBJ load skipped: {}", io.error);
	}

	seedOrbitGraph();
}

bool LowPolyApp::centralBedRect(float& outX, float& outY, float& outW, float& outH) const {
	outX = 0.f;
	outY = 0.f;
	outW = static_cast<float>(m_engine->getWindowWidth());
	outH = static_cast<float>(m_engine->getWindowHeight());
	if (auto* ui = m_engine->getUiManager()) {
		float cx = 0.f, cy = 0.f, cw = 0.f, ch = 0.f;
		if (ui->centralViewRect(cx, cy, cw, ch)) {
			outX = cx;
			outY = cy;
			outW = cw;
			outH = ch;
			return true;
		}
	}
	return false;
}

void LowPolyApp::handleViewportNav() {
	auto* ecs = m_engine->getECSManager();
	if (!ecs || m_camera == entt::null || !ecs->hasComponent<rigkit::ecs::COrbitDrive>(m_camera)) {
		m_navDragging = false;
		return;
	}
	GLFWwindow* win = m_engine->getWindow();
	if (!win) {
		m_navDragging = false;
		return;
	}
	if (rig::meshEdit::isOverOrUsing()) {
		m_navDragging = false;
		return;
	}

	float bedX = 0.f, bedY = 0.f, bedW = 0.f, bedH = 0.f;
	centralBedRect(bedX, bedY, bedW, bedH);

	double mx = 0.0, my = 0.0;
	glfwGetCursorPos(win, &mx, &my);
	const bool overBed = mx >= bedX && my >= bedY && mx < bedX + bedW && my < bedY + bedH;
	const bool uiBlocks = ImGui::GetIO().WantCaptureMouse && !overBed;

	auto& orbit = ecs->getComponent<rigkit::ecs::COrbitDrive>(m_camera);
	constexpr float kPitchLimit = 1.4f;
	const bool mmb = glfwGetMouseButton(win, GLFW_MOUSE_BUTTON_MIDDLE) == GLFW_PRESS;
	const bool shift = (glfwGetKey(win, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) ||
					   (glfwGetKey(win, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS);

	auto applyEye = [&]() {
		orbit.pitch = std::clamp(orbit.pitch, -kPitchLimit, kPitchLimit);
		orbit.radius = std::clamp(orbit.radius, 1.5f, 20.f);
		const float cp = std::cos(orbit.pitch);
		const float sp = std::sin(orbit.pitch);
		const float sy = std::sin(orbit.yaw);
		const float cy = std::cos(orbit.yaw);
		const glm::vec3 eye = orbit.target + glm::vec3{sy * cp * orbit.radius, sp * orbit.radius,
													   cy * cp * orbit.radius};
		orbit.height = sp * orbit.radius;
		rig::lookAt(ecs->getComponent<rigkit::ecs::CTransform>(m_camera), eye, orbit.target);
	};

	if (mmb && overBed && !uiBlocks) {
		if (!m_navDragging) {
			m_navDragging = true;
			m_navLastX = mx;
			m_navLastY = my;
		} else {
			const float dx = static_cast<float>(mx - m_navLastX);
			const float dy = static_cast<float>(my - m_navLastY);
			m_navLastX = mx;
			m_navLastY = my;
			if (shift) {
				const float cp = std::cos(orbit.pitch);
				const float sp = std::sin(orbit.pitch);
				const float sy = std::sin(orbit.yaw);
				const float cy = std::cos(orbit.yaw);
				const glm::vec3 right{cy, 0.f, -sy};
				const glm::vec3 up{-sy * sp, cp, -cy * sp};
				const float scale = orbit.radius * 0.0025f;
				orbit.target += (-dx * right + dy * up) * scale;
			} else {
				orbit.yaw -= dx * 0.005f;
				orbit.pitch = std::clamp(orbit.pitch + dy * 0.005f, -kPitchLimit, kPitchLimit);
			}
			applyEye();
		}
	} else {
		m_navDragging = false;
	}

	// Wheel zoom when cursor is over the 3D bed.
	if (overBed && !uiBlocks) {
		const float wheel = ImGui::GetIO().MouseWheel;
		if (std::abs(wheel) > 1e-4f) {
			orbit.radius = std::clamp(orbit.radius * (wheel > 0.f ? 0.9f : 1.1f), 1.5f, 20.f);
			applyEye();
		}
	}
}

void LowPolyApp::handleViewportPick() {
	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		return;
	}
	GLFWwindow* win = m_engine->getWindow();
	if (!win) {
		return;
	}

	bool pickEnabled = true;
	bool paintOnPick = false;
	int brush = 8;
	if (auto* ui = m_engine->getUiManager()) {
		if (auto* wm = ui->getWindowManager()) {
			if (auto paint = wm->getWindow<rigkit::TexturePaintWindow>("Texture Paint")) {
				pickEnabled = paint->viewportPickEnabled();
				paintOnPick = paint->paintOnPick();
				brush = paint->brushIndex();
			}
		}
	}
	if (!pickEnabled) {
		return;
	}

	float bedX = 0.f, bedY = 0.f, bedW = 0.f, bedH = 0.f;
	centralBedRect(bedX, bedY, bedW, bedH);
	double mx = 0.0, my = 0.0;
	glfwGetCursorPos(win, &mx, &my);
	const bool overBed = mx >= bedX && my >= bedY && mx < bedX + bedW && my < bedY + bedH;
	if ((ImGui::GetIO().WantCaptureMouse && !overBed) || rig::meshEdit::isOverOrUsing() ||
		m_navDragging) {
		return;
	}

	static bool wasDown = false;
	const bool down = glfwGetMouseButton(win, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
	const bool clicked = down && !wasDown;
	wasDown = down;
	if (!clicked) {
		return;
	}

	const float localX = static_cast<float>(mx) - bedX;
	const float localY = static_cast<float>(my) - bedY;
	if (localX < 0.f || localY < 0.f || localX >= bedW || localY >= bedH) {
		return;
	}

	const bool toggle = (glfwGetKey(win, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) ||
						(glfwGetKey(win, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS);

	if (m_editMode == MeshEditMode::Vertex) {
		rig::meshEdit::PickHit vhit;
		if (rig::meshEdit::pickVertex(*ecs, static_cast<int>(bedW), static_cast<int>(bedH), localX,
									  localY, vhit)) {
			rig::meshEdit::applyVertexPick(*ecs, vhit, toggle);
		}
		return;
	}

	rig::meshEdit::PickHit hit;
	if (!rig::meshEdit::pickFace(*ecs, static_cast<int>(bedW), static_cast<int>(bedH), localX,
								 localY, hit)) {
		if (m_editMode == MeshEditMode::Object && !toggle) {
			rigkit::selectEntityOnly(*ecs, entt::null);
		}
		return;
	}

	// Object mode: click = object. Face mode / paint / Ctrl = faces.
	if (m_editMode == MeshEditMode::Face || paintOnPick || toggle) {
		rig::meshEdit::applyFacePick(*ecs, hit, toggle);
	} else {
		rigkit::selectEntityOnly(*ecs, hit.entity);
		if (ecs->hasComponent<rigkit::ecs::CFaceSelection>(hit.entity)) {
			ecs->getComponent<rigkit::ecs::CFaceSelection>(hit.entity).clear();
		}
		if (ecs->hasComponent<rigkit::ecs::CVertexSelection>(hit.entity)) {
			ecs->getComponent<rigkit::ecs::CVertexSelection>(hit.entity).clear();
		}
	}

	if (paintOnPick && ecs->hasComponent<rigkit::ecs::CMesh>(hit.entity)) {
		auto& mesh = ecs->getComponent<rigkit::ecs::CMesh>(hit.entity);
		if (mesh.facePalette.size() <= hit.face) {
			mesh.facePalette.resize(hit.face + 1, 0);
		}
		const uint8_t idx = static_cast<uint8_t>(brush & 15);
		mesh.facePalette[hit.face] = idx;

		rigkit::ecs::CIndexedAtlas* atlas = nullptr;
		auto atlases = ecs->view<rigkit::ecs::CIndexedAtlas>();
		for (auto a : atlases) {
			atlas = &atlases.get<rigkit::ecs::CIndexedAtlas>(a);
			break;
		}
		if (atlas && mesh.texcoords.size() == mesh.positions.size()) {
			uint32_t begin = 0, count = 0;
			if (rigkit::ecs::meshFaceRange(mesh, hit.face, begin, count)) {
				glm::vec2 uv{0.f, 0.f};
				uint32_t n = 0;
				for (uint32_t c = 0; c < count; ++c) {
					const uint32_t vi = rigkit::ecs::meshFaceCorner(mesh, hit.face, c);
					if (vi < mesh.texcoords.size()) {
						uv += mesh.texcoords[vi];
						++n;
					}
				}
				if (n > 0) {
					uv /= static_cast<float>(n);
					const int x = static_cast<int>(uv.x * static_cast<float>(atlas->width));
					const int y = static_cast<int>(uv.y * static_cast<float>(atlas->height));
					atlas->stamp(x, y, idx, 2);
				}
			}
		}
	}
}

void LowPolyApp::update(float dt) {
	(void)dt;
	resolveCamera();
	handleViewportNav();

	auto* ecs = m_engine->getECSManager();
	if (ecs && m_camera != entt::null && ecs->hasComponent<rigkit::ecs::COrbitDrive>(m_camera)) {
		auto& orbit = ecs->getComponent<rigkit::ecs::COrbitDrive>(m_camera);
		orbit.speed = std::max(0.f, orbit.speed);
		orbit.radius = std::clamp(orbit.radius, 1.5f, 20.f);
		orbit.pitch = std::clamp(orbit.pitch, -1.4f, 1.4f);
		orbit.height = std::sin(orbit.pitch) * orbit.radius;
		// Speed 0 (or Space off) → no yaw.
		orbit.enabled =
			m_orbit && orbit.speed > 1e-4f && !m_navDragging && !rig::meshEdit::isUsing();
		m_orbitSpeed = orbit.speed;
	}

	if (GLFWwindow* win = m_engine->getWindow()) {
		static bool spaceWasDown = false;
		static bool tabWasDown = false;
		const bool spaceDown = glfwGetKey(win, GLFW_KEY_SPACE) == GLFW_PRESS;
		const bool tabDown = glfwGetKey(win, GLFW_KEY_TAB) == GLFW_PRESS;
		if (spaceDown && !spaceWasDown && !ImGui::GetIO().WantCaptureKeyboard) {
			m_orbit = !m_orbit;
			spdlog::info("[lowpoly] auto-orbit {}", m_orbit ? "on" : "off");
		}
		if (tabDown && !tabWasDown && !ImGui::GetIO().WantCaptureKeyboard) {
			m_editMode = static_cast<MeshEditMode>((static_cast<int>(m_editMode) + 1) % 3);
			const char* name = "Object";
			if (m_editMode == MeshEditMode::Vertex) {
				name = "Vertex";
			} else if (m_editMode == MeshEditMode::Face) {
				name = "Face";
			}
			spdlog::info("[lowpoly] {} mode", name);
		}
		spaceWasDown = spaceDown;
		tabWasDown = tabDown;
	}

	handleViewportPick();
	syncEditorChrome();
}
