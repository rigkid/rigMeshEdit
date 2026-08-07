#include "MeshGizmo.h"

#include "CCamera.h"
#include "CRelationship.h"
#include "CSelection.h"
#include "CTransform.h"
#include "SHierarchy.h"

#include <imgui.h>
#include <ImGuizmo.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <cmath>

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

} // namespace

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

	const auto& camera = ecs.getComponent<rigkit::ecs::CCamera>(cam);
	const auto& camXf = ecs.getComponent<rigkit::ecs::CTransform>(cam);
	const float aspect = w / h;
	const glm::mat4 view = rigkit::ecs::CCamera::viewMatrix(camXf);
	const glm::mat4 proj = camera.projectionMatrix(aspect);

	auto& transform = ecs.getComponent<rigkit::ecs::CTransform>(sel);
	glm::mat4 matrix = transform.world;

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
		const glm::mat4 local = glm::inverse(parentWorld) * matrix;
		applyLocalMatrix(transform, local);
		rigkit::ecs::SHierarchy(ecs);
	}

	dl->PopClipRect();
	return true;
}

bool isUsing() {
	return ImGuizmo::IsUsing();
}

bool isOverOrUsing() {
	return ImGuizmo::IsUsing() || ImGuizmo::IsOver();
}

} // namespace meshEdit
} // namespace rig

