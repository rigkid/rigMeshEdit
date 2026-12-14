#include "MeshGizmo.h"

#include "CCamera.h"
#include "CFaceSelection.h"
#include "CMesh.h"
#include "CRelationship.h"
#include "CSelection.h"
#include "CTransform.h"
#include "CVertexSelection.h"
#include "MeshFaces.h"
#include "SHierarchy.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#if defined(RIGKIT_HAS_RIGIMGUI)
#include <imgui.h>
#include <ImGuizmo.h>
#endif
#include <cmath>
#include <unordered_set>
#include <vector>

namespace rig {
namespace meshEdit {
namespace {

ImGuizmo::OPERATION toImOp(Operation op) {
	switch (op) {
	case Operation::Rotate:
		return ImGuizmo::ROTATE;
	case Operation::Scale:
		return ImGuizmo::SCALE;
	case Operation::Translate:
	default:
		return ImGuizmo::TRANSLATE;
	}
}

entt::entity firstSelected(rigkit::MEcs& ecs) {
	auto view = ecs.view<rigkit::ecs::CSelection, rigkit::ecs::CTransform>();
	for (auto entity : view) {
		const auto& sel = view.get<rigkit::ecs::CSelection>(entity);
		if (sel.isSelected || sel.isMultiSelected) {
			return entity;
		}
	}
	return entt::null;
}

entt::entity activeCamera(rigkit::MEcs& ecs) {
	auto view = ecs.view<rigkit::ecs::CTransform, rigkit::ecs::CCamera>();
	for (auto entity : view) {
		if (view.get<rigkit::ecs::CCamera>(entity).active) {
			return entity;
		}
	}
	return entt::null;
}

void applyLocalMatrix(rigkit::ecs::CTransform& transform, const glm::mat4& local) {
	float t[3], rDeg[3], s[3];
	ImGuizmo::DecomposeMatrixToComponents(glm::value_ptr(local), t, rDeg, s);
	transform.position = {t[0], t[1], t[2]};
	transform.setEulerRadians(
		{glm::radians(rDeg[0]), glm::radians(rDeg[1]), glm::radians(rDeg[2])});
	transform.scale = {s[0], s[1], s[2]};
}

std::vector<uint32_t> uniqueFaceVerts(const rigkit::ecs::CMesh& mesh,
									  const std::vector<uint32_t>& faces) {
	std::unordered_set<uint32_t> seen;
	std::vector<uint32_t> out;
	out.reserve(faces.size() * 4);
	for (uint32_t f : faces) {
		uint32_t begin = 0, count = 0;
		if (!rigkit::ecs::meshFaceRange(mesh, f, begin, count)) {
			continue;
		}
		for (uint32_t c = 0; c < count; ++c) {
			const uint32_t i = rigkit::ecs::meshFaceCorner(mesh, f, c);
			if (seen.insert(i).second) {
				out.push_back(i);
			}
		}
	}
	return out;
}

glm::vec3 localCentroid(const rigkit::ecs::CMesh& mesh, const std::vector<uint32_t>& verts) {
	glm::vec3 c{0.f};
	if (verts.empty()) {
		return c;
	}
	for (uint32_t i : verts) {
		c += mesh.positions[i];
	}
	return c / static_cast<float>(verts.size());
}

glm::vec3 localAabbCenter(const rigkit::ecs::CMesh& mesh) {
	if (mesh.positions.empty()) {
		return {0.f, 0.f, 0.f};
	}
	glm::vec3 mn = mesh.positions[0];
	glm::vec3 mx = mesh.positions[0];
	for (const auto& p : mesh.positions) {
		mn = glm::min(mn, p);
		mx = glm::max(mx, p);
	}
	return 0.5f * (mn + mx);
}

/**
 * @brief Gizmo at vert centroid; Move/Rotate/Scale mutates those mesh positions.
 */
bool drawMeshVerts(rigkit::MEcs& ecs, entt::entity sel, entt::entity cam,
				   const std::vector<uint32_t>& verts, float x, float y, float w, float h,
				   GizmoState& state) {
	if (verts.empty() || !ecs.hasComponent<rigkit::ecs::CMesh>(sel)) {
		return false;
	}
	auto& mesh = ecs.getComponent<rigkit::ecs::CMesh>(sel);

	const auto& camera = ecs.getComponent<rigkit::ecs::CCamera>(cam);
	const auto& camXf = ecs.getComponent<rigkit::ecs::CTransform>(cam);
	const auto& transform = ecs.getComponent<rigkit::ecs::CTransform>(sel);
	const float aspect = w / h;
	const glm::mat4 view = rigkit::ecs::CCamera::viewMatrix(camXf);
	const glm::mat4 proj = camera.projectionMatrix(aspect);
	const glm::mat4 invWorld = glm::inverse(transform.world);

	const glm::vec3 localC = localCentroid(mesh, verts);
	const glm::vec4 worldC4 = transform.world * glm::vec4(localC, 1.f);
	const glm::vec3 worldC{worldC4.x, worldC4.y, worldC4.z};

	glm::mat4 start = transform.world;
	start[3] = glm::vec4(worldC, 1.f);
	glm::mat4 matrix = start;

	ImGuizmo::BeginFrame();
	ImGuizmo::SetOrthographic(camera.projection == rigkit::ecs::CCamera::Projection::Orthographic);
	ImDrawList* dl = ImGui::GetBackgroundDrawList();
	ImGuizmo::SetDrawlist(dl);
	ImGuizmo::SetRect(x, y, w, h);
	dl->PushClipRect(ImVec2(x, y), ImVec2(x + w, y + h), true);

	const ImGuizmo::MODE mode = state.localSpace ? ImGuizmo::LOCAL : ImGuizmo::WORLD;
	if (ImGuizmo::Manipulate(glm::value_ptr(view), glm::value_ptr(proj), toImOp(state.operation),
							 mode, glm::value_ptr(matrix))) {
		const glm::mat4 delta = matrix * glm::inverse(start);
		for (uint32_t i : verts) {
			if (i >= mesh.positions.size()) {
				continue;
			}
			const glm::vec4 world = transform.world * glm::vec4(mesh.positions[i], 1.f);
			const glm::vec4 moved = delta * world;
			const glm::vec4 local = invWorld * moved;
			mesh.positions[i] = {local.x, local.y, local.z};
		}
	}

	dl->PopClipRect();
	return true;
}

} // namespace

GizmoState& defaultGizmoState() {
	static GizmoState state;
	return state;
}

bool drawSelected(rigkit::MEcs& ecs, float x, float y, float w, float h, GizmoState& state) {
	if (w <= 1.f || h <= 1.f) {
		return false;
	}

	rigkit::ecs::SHierarchy(ecs);

	const entt::entity sel = firstSelected(ecs);
	const entt::entity cam = activeCamera(ecs);
	if (sel == entt::null || cam == entt::null) {
		return false;
	}

	// Vertex selection wins; else selected faces to welded verts.
	if (ecs.hasComponent<rigkit::ecs::CMesh>(sel) &&
		ecs.hasComponent<rigkit::ecs::CVertexSelection>(sel) &&
		!ecs.getComponent<rigkit::ecs::CVertexSelection>(sel).vertices.empty()) {
		return drawMeshVerts(ecs, sel, cam,
							 ecs.getComponent<rigkit::ecs::CVertexSelection>(sel).vertices, x, y, w,
							 h, state);
	}
	if (ecs.hasComponent<rigkit::ecs::CMesh>(sel) &&
		ecs.hasComponent<rigkit::ecs::CFaceSelection>(sel) &&
		!ecs.getComponent<rigkit::ecs::CFaceSelection>(sel).faces.empty()) {
		const auto verts =
			uniqueFaceVerts(ecs.getComponent<rigkit::ecs::CMesh>(sel),
							ecs.getComponent<rigkit::ecs::CFaceSelection>(sel).faces);
		return drawMeshVerts(ecs, sel, cam, verts, x, y, w, h, state);
	}

	const auto& camera = ecs.getComponent<rigkit::ecs::CCamera>(cam);
	const auto& camXf = ecs.getComponent<rigkit::ecs::CTransform>(cam);
	const float aspect = w / h;
	const glm::mat4 view = rigkit::ecs::CCamera::viewMatrix(camXf);
	const glm::mat4 proj = camera.projectionMatrix(aspect);

	auto& transform = ecs.getComponent<rigkit::ecs::CTransform>(sel);
	glm::mat4 start = transform.world;
	if (ecs.hasComponent<rigkit::ecs::CMesh>(sel)) {
		const auto& mesh = ecs.getComponent<rigkit::ecs::CMesh>(sel);
		if (!mesh.positions.empty()) {
			const glm::vec3 localC = localAabbCenter(mesh);
			const glm::vec4 worldC = transform.world * glm::vec4(localC, 1.f);
			start[3] = glm::vec4(worldC.x, worldC.y, worldC.z, 1.f);
		}
	}
	glm::mat4 matrix = start;

	glm::mat4 parentWorld(1.0f);
	if (ecs.hasComponent<rigkit::ecs::CRelationship>(sel)) {
		const auto parent = ecs.getComponent<rigkit::ecs::CRelationship>(sel).parent;
		if (parent != entt::null && ecs.hasComponent<rigkit::ecs::CTransform>(parent)) {
			parentWorld = ecs.getComponent<rigkit::ecs::CTransform>(parent).world;
		}
	}

	ImGuizmo::BeginFrame();
	ImGuizmo::SetOrthographic(camera.projection == rigkit::ecs::CCamera::Projection::Orthographic);
	// Background list sits under panels; SetRect + clip keep handles in the GL bed.
	ImDrawList* dl = ImGui::GetBackgroundDrawList();
	ImGuizmo::SetDrawlist(dl);
	ImGuizmo::SetRect(x, y, w, h);
	dl->PushClipRect(ImVec2(x, y), ImVec2(x + w, y + h), true);

	const ImGuizmo::MODE mode = state.localSpace ? ImGuizmo::LOCAL : ImGuizmo::WORLD;
	if (ImGuizmo::Manipulate(glm::value_ptr(view), glm::value_ptr(proj), toImOp(state.operation),
							 mode, glm::value_ptr(matrix))) {
		const glm::mat4 delta = matrix * glm::inverse(start);
		const glm::mat4 newWorld = delta * transform.world;
		applyLocalMatrix(transform, glm::inverse(parentWorld) * newWorld);
		rigkit::ecs::SHierarchy(ecs);
	}

	dl->PopClipRect();
	return true;
}

bool isUsing() {
	if (!ImGui::GetCurrentContext()) {
		return false;
	}
	return ImGuizmo::IsUsing();
}

bool isOverOrUsing() {
	if (!ImGui::GetCurrentContext()) {
		return false;
	}
	return ImGuizmo::IsUsing() || ImGuizmo::IsOver();
}

} // namespace meshEdit
} // namespace rig
