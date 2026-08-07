#include "MeshPick.h"

#include "CCamera.h"
#include "CFaceSelection.h"
#include "CMesh.h"
#include "CSelection.h"
#include "CTransform.h"
#include "SHierarchy.h"

#include <imgui.h>
#include <ImGuizmo.h>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <limits>

namespace rig {
namespace meshEdit {
namespace {

bool intersectTriangle(const glm::vec3& orig, const glm::vec3& dir, const glm::vec3& v0,
					   const glm::vec3& v1, const glm::vec3& v2, float& outT) {
	const float eps = 1e-7f;
	const glm::vec3 e1 = v1 - v0;
	const glm::vec3 e2 = v2 - v0;
	const glm::vec3 pvec = glm::cross(dir, e2);
	const float det = glm::dot(e1, pvec);
	if (std::fabs(det) < eps) {
		return false;
	}
	const float invDet = 1.0f / det;
	const glm::vec3 tvec = orig - v0;
	const float u = glm::dot(tvec, pvec) * invDet;
	if (u < 0.0f || u > 1.0f) {
		return false;
	}
	const glm::vec3 qvec = glm::cross(tvec, e1);
	const float v = glm::dot(dir, qvec) * invDet;
	if (v < 0.0f || u + v > 1.0f) {
		return false;
	}
	const float t = glm::dot(e2, qvec) * invDet;
	if (t < eps) {
		return false;
	}
	outT = t;
	return true;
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

void clearEntitySelection(rigkit::MEcs& ecs) {
	auto view = ecs.view<rigkit::ecs::CSelection>();
	for (auto entity : view) {
		auto& sel = view.get<rigkit::ecs::CSelection>(entity);
		sel.isSelected = false;
		sel.isMultiSelected = false;
		sel.selectionIndex = -1;
	}
}

} // namespace

bool pickFace(rigkit::MEcs& ecs, int viewportW, int viewportH, float mouseX, float mouseY,
			  PickHit& out) {
	out = {};
	if (viewportW <= 0 || viewportH <= 0) {
		return false;
	}

	rigkit::ecs::SHierarchy(ecs);

	const entt::entity cam = activeCamera(ecs);
	if (cam == entt::null) {
		return false;
	}

	const auto& camera = ecs.getComponent<rigkit::ecs::CCamera>(cam);
	const auto& camXf = ecs.getComponent<rigkit::ecs::CTransform>(cam);
	const float aspect = static_cast<float>(viewportW) / static_cast<float>(viewportH);
	const glm::mat4 view = rigkit::ecs::CCamera::viewMatrix(camXf);
	const glm::mat4 proj = camera.projectionMatrix(aspect);
	const glm::mat4 invVP = glm::inverse(proj * view);

	const float ndcX = (2.0f * mouseX) / static_cast<float>(viewportW) - 1.0f;
	const float ndcY = 1.0f - (2.0f * mouseY) / static_cast<float>(viewportH);

	const glm::vec4 nearH = invVP * glm::vec4(ndcX, ndcY, -1.0f, 1.0f);
	const glm::vec4 farH = invVP * glm::vec4(ndcX, ndcY, 1.0f, 1.0f);
	if (std::fabs(nearH.w) < 1e-8f || std::fabs(farH.w) < 1e-8f) {
		return false;
	}
	const glm::vec3 nearP = glm::vec3(nearH) / nearH.w;
	const glm::vec3 farP = glm::vec3(farH) / farH.w;
	const glm::vec3 orig = nearP;
	const glm::vec3 dir = glm::normalize(farP - nearP);

	float bestT = std::numeric_limits<float>::max();
	entt::entity bestEntity = entt::null;
	uint32_t bestFace = 0;

	auto meshes = ecs.view<rigkit::ecs::CTransform, rigkit::ecs::CMesh>();
	for (auto entity : meshes) {
		const auto& mesh = meshes.get<rigkit::ecs::CMesh>(entity);
		if (mesh.mode != rigkit::ecs::CMesh::Mode::Triangles || mesh.positions.empty()) {
			continue;
		}
		const glm::mat4& world = meshes.get<rigkit::ecs::CTransform>(entity).world;

		auto testTri = [&](uint32_t face, uint32_t i0, uint32_t i1, uint32_t i2) {
			if (i0 >= mesh.positions.size() || i1 >= mesh.positions.size() ||
				i2 >= mesh.positions.size()) {
				return;
			}
			const glm::vec3 v0 = glm::vec3(world * glm::vec4(mesh.positions[i0], 1.0f));
			const glm::vec3 v1 = glm::vec3(world * glm::vec4(mesh.positions[i1], 1.0f));
			const glm::vec3 v2 = glm::vec3(world * glm::vec4(mesh.positions[i2], 1.0f));
			float t = 0.f;
			if (!intersectTriangle(orig, dir, v0, v1, v2, t)) {
				return;
			}
			if (t < bestT) {
				bestT = t;
				bestEntity = entity;
				bestFace = face;
			}
		};

		if (mesh.indices.empty()) {
			uint32_t face = 0;
			for (size_t i = 0; i + 2 < mesh.positions.size(); i += 3, ++face) {
				testTri(face, static_cast<uint32_t>(i), static_cast<uint32_t>(i + 1),
						static_cast<uint32_t>(i + 2));
			}
		} else {
			uint32_t face = 0;
			for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3, ++face) {
				testTri(face, mesh.indices[i], mesh.indices[i + 1], mesh.indices[i + 2]);
			}
		}
	}

	if (bestEntity == entt::null) {
		return false;
	}
	out.entity = bestEntity;
	out.face = bestFace;
	out.t = bestT;
	return true;
}

void applyFacePick(rigkit::MEcs& ecs, const PickHit& hit, bool toggleFace) {
	if (hit.entity == entt::null) {
		return;
	}

	clearEntitySelection(ecs);
	rigkit::ecs::CSelection sel;
	sel.isSelected = true;
	sel.selectionIndex = 0;
	if (ecs.hasComponent<rigkit::ecs::CSelection>(hit.entity)) {
		ecs.getComponent<rigkit::ecs::CSelection>(hit.entity) = sel;
	} else {
		ecs.addComponent<rigkit::ecs::CSelection>(hit.entity, sel);
	}

	if (!ecs.hasComponent<rigkit::ecs::CFaceSelection>(hit.entity)) {
		ecs.addComponent<rigkit::ecs::CFaceSelection>(hit.entity, rigkit::ecs::CFaceSelection{});
	}
	auto& faces = ecs.getComponent<rigkit::ecs::CFaceSelection>(hit.entity);
	if (toggleFace) {
		faces.toggle(hit.face);
	} else {
		faces.faces.clear();
		faces.faces.push_back(hit.face);
	}
}

} // namespace meshEdit
} // namespace rig
