#include "MeshPick.h"

#include "CCamera.h"
#include "CFaceSelection.h"
#include "CInstance.h"
#include "CMesh.h"
#include "CRenderVisibility.h"
#include "CSelection.h"
#include "CSphere.h"
#include "CTransform.h"
#include "CVertexSelection.h"
#include "MeshFaces.h"
#include "SHierarchy.h"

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

void selectMeshEntity(rigkit::MEcs& ecs, entt::entity entity) {
	clearEntitySelection(ecs);
	rigkit::ecs::CSelection sel;
	sel.isSelected = true;
	sel.selectionIndex = 0;
	if (ecs.hasComponent<rigkit::ecs::CSelection>(entity)) {
		ecs.getComponent<rigkit::ecs::CSelection>(entity) = sel;
	} else {
		ecs.addComponent<rigkit::ecs::CSelection>(entity, sel);
	}
}

bool isVisibleEntity(rigkit::MEcs& ecs, entt::entity e) {
	return !ecs.hasComponent<rigkit::ecs::CRenderVisibility>(e) ||
		   ecs.getComponent<rigkit::ecs::CRenderVisibility>(e).visible;
}

bool makeViewportRay(rigkit::MEcs& ecs, int viewportW, int viewportH, float mouseX, float mouseY,
					 glm::vec3& outOrig, glm::vec3& outDir) {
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
	outOrig = nearP;
	outDir = glm::normalize(farP - nearP);
	return true;
}

bool intersectSphereWorld(const glm::vec3& orig, const glm::vec3& dir, const glm::mat4& world,
						  float radius, float& outT) {
	if (radius <= 1e-6f) {
		return false;
	}
	const float det = glm::determinant(glm::mat3(world));
	if (std::fabs(det) < 1e-9f) {
		return false;
	}
	const glm::mat4 invWorld = glm::inverse(world);
	const glm::vec3 lo = glm::vec3(invWorld * glm::vec4(orig, 1.0f));
	const glm::vec3 ld = glm::vec3(invWorld * glm::vec4(dir, 0.0f));
	const float a = glm::dot(ld, ld);
	if (a < 1e-12f) {
		return false;
	}
	const float b = glm::dot(lo, ld);
	const float c = glm::dot(lo, lo) - radius * radius;
	const float disc = b * b - a * c;
	if (disc < 0.0f) {
		return false;
	}
	const float sqrtD = std::sqrt(disc);
	float t = (-b - sqrtD) / a;
	if (t < 1e-5f) {
		t = (-b + sqrtD) / a;
	}
	if (t < 1e-5f) {
		return false;
	}
	outT = t;
	return true;
}

void testMeshRay(const rigkit::ecs::CMesh& mesh, const glm::mat4& world, const glm::vec3& orig,
				 const glm::vec3& dir, entt::entity entity, float& bestT, entt::entity& bestEntity,
				 uint32_t& bestTri) {
	if (mesh.mode != rigkit::ecs::CMesh::Mode::Triangles || mesh.positions.empty()) {
		return;
	}
	auto testTri = [&](uint32_t tri, uint32_t i0, uint32_t i1, uint32_t i2) {
		if (i0 >= mesh.positions.size() || i1 >= mesh.positions.size() ||
			i2 >= mesh.positions.size()) {
			return;
		}
		const glm::vec3 v0 = glm::vec3(world * glm::vec4(mesh.positions[i0], 1.0f));
		const glm::vec3 v1 = glm::vec3(world * glm::vec4(mesh.positions[i1], 1.0f));
		const glm::vec3 v2 = glm::vec3(world * glm::vec4(mesh.positions[i2], 1.0f));
		float t = 0.f;
		if (intersectTriangle(orig, dir, v0, v1, v2, t) && t < bestT) {
			bestT = t;
			bestEntity = entity;
			bestTri = tri;
		}
	};
	if (mesh.indices.empty()) {
		uint32_t tri = 0;
		for (size_t i = 0; i + 2 < mesh.positions.size(); i += 3, ++tri) {
			testTri(tri, static_cast<uint32_t>(i), static_cast<uint32_t>(i + 1),
					static_cast<uint32_t>(i + 2));
		}
	} else {
		uint32_t tri = 0;
		for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3, ++tri) {
			testTri(tri, mesh.indices[i], mesh.indices[i + 1], mesh.indices[i + 2]);
		}
	}
}

} // namespace

bool pickFace(rigkit::MEcs& ecs, int viewportW, int viewportH, float mouseX, float mouseY,
			  PickHit& out) {
	out = {};
	glm::vec3 orig{};
	glm::vec3 dir{};
	if (!makeViewportRay(ecs, viewportW, viewportH, mouseX, mouseY, orig, dir)) {
		return false;
	}

	float bestT = std::numeric_limits<float>::max();
	entt::entity bestEntity = entt::null;
	uint32_t bestTri = 0;

	auto meshes = ecs.view<rigkit::ecs::CTransform, rigkit::ecs::CMesh>();
	for (auto entity : meshes) {
		if (!isVisibleEntity(ecs, entity)) {
			continue;
		}
		testMeshRay(meshes.get<rigkit::ecs::CMesh>(entity),
					meshes.get<rigkit::ecs::CTransform>(entity).world, orig, dir, entity, bestT,
					bestEntity, bestTri);
	}

	if (bestEntity == entt::null) {
		return false;
	}
	out.entity = bestEntity;
	out.face = rigkit::ecs::meshTriangleToFace(meshes.get<rigkit::ecs::CMesh>(bestEntity), bestTri);
	out.t = bestT;
	return true;
}

bool pickObject(rigkit::MEcs& ecs, int viewportW, int viewportH, float mouseX, float mouseY,
				PickHit& out) {
	out = {};
	glm::vec3 orig{};
	glm::vec3 dir{};
	if (!makeViewportRay(ecs, viewportW, viewportH, mouseX, mouseY, orig, dir)) {
		return false;
	}

	float bestT = std::numeric_limits<float>::max();
	entt::entity bestEntity = entt::null;
	uint32_t bestTri = 0;

	auto meshes = ecs.view<rigkit::ecs::CTransform, rigkit::ecs::CMesh>();
	for (auto entity : meshes) {
		if (!isVisibleEntity(ecs, entity)) {
			continue;
		}
		testMeshRay(meshes.get<rigkit::ecs::CMesh>(entity),
					meshes.get<rigkit::ecs::CTransform>(entity).world, orig, dir, entity, bestT,
					bestEntity, bestTri);
	}

	auto spheres = ecs.view<rigkit::ecs::CTransform, rigkit::ecs::CSphere>();
	for (auto entity : spheres) {
		if (!isVisibleEntity(ecs, entity)) {
			continue;
		}
		const auto& sphere = spheres.get<rigkit::ecs::CSphere>(entity);
		float t = 0.f;
		if (intersectSphereWorld(orig, dir, spheres.get<rigkit::ecs::CTransform>(entity).world,
								 sphere.radius, t) &&
			t < bestT) {
			bestT = t;
			bestEntity = entity;
			bestTri = 0;
		}
	}

	auto instances = ecs.view<rigkit::ecs::CTransform, rigkit::ecs::CInstance>();
	for (auto entity : instances) {
		if (!isVisibleEntity(ecs, entity)) {
			continue;
		}
		const auto source = instances.get<rigkit::ecs::CInstance>(entity).source;
		if (!ecs.registry().valid(source) || !ecs.hasComponent<rigkit::ecs::CMesh>(source) ||
			!isVisibleEntity(ecs, source)) {
			continue;
		}
		testMeshRay(ecs.getComponent<rigkit::ecs::CMesh>(source),
					instances.get<rigkit::ecs::CTransform>(entity).world, orig, dir, entity, bestT,
					bestEntity, bestTri);
	}

	if (bestEntity == entt::null) {
		return false;
	}
	out.entity = bestEntity;
	if (ecs.hasComponent<rigkit::ecs::CMesh>(bestEntity)) {
		out.face = rigkit::ecs::meshTriangleToFace(ecs.getComponent<rigkit::ecs::CMesh>(bestEntity),
												   bestTri);
	}
	out.t = bestT;
	return true;
}

bool pickVertex(rigkit::MEcs& ecs, int viewportW, int viewportH, float mouseX, float mouseY,
				PickHit& out, float pixelRadius) {
	out = {};
	if (viewportW <= 0 || viewportH <= 0 || pixelRadius <= 0.f) {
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
	const glm::mat4 viewProj = proj * view;

	const float radius2 = pixelRadius * pixelRadius;
	float bestDist2 = radius2;
	float bestDepth = std::numeric_limits<float>::max();
	entt::entity bestEntity = entt::null;
	uint32_t bestVertex = std::numeric_limits<uint32_t>::max();

	auto meshes = ecs.view<rigkit::ecs::CTransform, rigkit::ecs::CMesh>();
	for (auto entity : meshes) {
		const auto& mesh = meshes.get<rigkit::ecs::CMesh>(entity);
		if (mesh.positions.empty()) {
			continue;
		}
		const glm::mat4& world = meshes.get<rigkit::ecs::CTransform>(entity).world;
		for (uint32_t i = 0; i < static_cast<uint32_t>(mesh.positions.size()); ++i) {
			const glm::vec4 clip = viewProj * world * glm::vec4(mesh.positions[i], 1.f);
			if (std::fabs(clip.w) < 1e-8f) {
				continue;
			}
			const float invW = 1.f / clip.w;
			const float ndcX = clip.x * invW;
			const float ndcY = clip.y * invW;
			const float ndcZ = clip.z * invW;
			if (ndcZ < -1.f || ndcZ > 1.f) {
				continue;
			}
			const float sx = (ndcX * 0.5f + 0.5f) * static_cast<float>(viewportW);
			const float sy = (1.f - (ndcY * 0.5f + 0.5f)) * static_cast<float>(viewportH);
			const float dx = sx - mouseX;
			const float dy = sy - mouseY;
			const float d2 = dx * dx + dy * dy;
			if (d2 > bestDist2 + 1e-4f) {
				continue;
			}
			if (d2 < bestDist2 - 1e-4f || ndcZ < bestDepth) {
				bestDist2 = d2;
				bestDepth = ndcZ;
				bestEntity = entity;
				bestVertex = i;
			}
		}
	}

	if (bestEntity == entt::null) {
		return false;
	}
	out.entity = bestEntity;
	out.vertex = bestVertex;
	out.t = bestDepth;
	return true;
}

void applyFacePick(rigkit::MEcs& ecs, const PickHit& hit, bool toggleFace) {
	if (hit.entity == entt::null) {
		return;
	}

	selectMeshEntity(ecs, hit.entity);

	if (ecs.hasComponent<rigkit::ecs::CVertexSelection>(hit.entity)) {
		ecs.getComponent<rigkit::ecs::CVertexSelection>(hit.entity).clear();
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

void applyVertexPick(rigkit::MEcs& ecs, const PickHit& hit, bool toggleVertex) {
	if (hit.entity == entt::null || hit.vertex == std::numeric_limits<uint32_t>::max()) {
		return;
	}

	selectMeshEntity(ecs, hit.entity);

	if (ecs.hasComponent<rigkit::ecs::CFaceSelection>(hit.entity)) {
		ecs.getComponent<rigkit::ecs::CFaceSelection>(hit.entity).clear();
	}

	if (!ecs.hasComponent<rigkit::ecs::CVertexSelection>(hit.entity)) {
		ecs.addComponent<rigkit::ecs::CVertexSelection>(hit.entity,
														rigkit::ecs::CVertexSelection{});
	}
	auto& verts = ecs.getComponent<rigkit::ecs::CVertexSelection>(hit.entity);
	if (toggleVertex) {
		verts.toggle(hit.vertex);
	} else {
		verts.vertices.clear();
		verts.vertices.push_back(hit.vertex);
	}
}

} // namespace meshEdit
} // namespace rig
