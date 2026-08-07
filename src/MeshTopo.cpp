#include "MeshTopo.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>
#include <unordered_set>

namespace rig {
namespace meshEdit {
namespace {

glm::vec3 faceNormal(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) {
	const glm::vec3 n = glm::cross(b - a, c - a);
	const float len = glm::length(n);
	if (len < 1e-8f) {
		return {0.f, 1.f, 0.f};
	}
	return n / len;
}

uint32_t triangleCount(const rigkit::ecs::CMesh& mesh) {
	if (mesh.mode != rigkit::ecs::CMesh::Mode::Triangles) {
		return 0;
	}
	if (!mesh.indices.empty()) {
		return static_cast<uint32_t>(mesh.indices.size() / 3);
	}
	return static_cast<uint32_t>(mesh.positions.size() / 3);
}

bool faceVerts(const rigkit::ecs::CMesh& mesh, uint32_t face, uint32_t& i0, uint32_t& i1,
			   uint32_t& i2) {
	if (!mesh.indices.empty()) {
		const size_t base = static_cast<size_t>(face) * 3;
		if (base + 2 >= mesh.indices.size()) {
			return false;
		}
		i0 = mesh.indices[base];
		i1 = mesh.indices[base + 1];
		i2 = mesh.indices[base + 2];
	} else {
		i0 = face * 3;
		i1 = face * 3 + 1;
		i2 = face * 3 + 2;
	}
	return i0 < mesh.positions.size() && i1 < mesh.positions.size() && i2 < mesh.positions.size();
}

uint64_t edgeKey(uint32_t a, uint32_t b) {
	const uint32_t lo = a < b ? a : b;
	const uint32_t hi = a < b ? b : a;
	return (static_cast<uint64_t>(lo) << 32) | static_cast<uint64_t>(hi);
}

struct EdgeUse {
	int count = 0;
	uint32_t a = 0;
	uint32_t b = 0;
	uint8_t pal = 0;
};

TopoResult validateFaces(const rigkit::ecs::CMesh& mesh, const std::vector<uint32_t>& faces,
						 std::unordered_set<uint32_t>& selectedOut,
						 std::vector<uint32_t>& uniqueOut) {
	TopoResult result;
	if (mesh.mode != rigkit::ecs::CMesh::Mode::Triangles) {
		result.error = "requires triangle mesh";
		return result;
	}
	const uint32_t nFaces = triangleCount(mesh);
	if (nFaces == 0 || faces.empty()) {
		result.error = "no faces";
		return result;
	}
	selectedOut = std::unordered_set<uint32_t>(faces.begin(), faces.end());
	for (uint32_t f : selectedOut) {
		if (f >= nFaces) {
			result.error = "face index out of range";
			return result;
		}
	}
	uniqueOut.clear();
	uniqueOut.reserve(selectedOut.size());
	auto remaining = selectedOut;
	for (uint32_t f : faces) {
		if (remaining.erase(f)) {
			uniqueOut.push_back(f);
		}
	}
	result.ok = true;
	return result;
}

void ensureIndexed(rigkit::ecs::CMesh& mesh) {
	if (!mesh.indices.empty() || mesh.mode != rigkit::ecs::CMesh::Mode::Triangles) {
		return;
	}
	const uint32_t n = static_cast<uint32_t>(mesh.positions.size());
	mesh.indices.resize(n);
	for (uint32_t i = 0; i < n; ++i) {
		mesh.indices[i] = i;
	}
}

} // namespace

TopoResult compactVertices(rigkit::ecs::CMesh& mesh) {
	TopoResult result;
	if (mesh.positions.empty()) {
		result.ok = true;
		return result;
	}
	ensureIndexed(mesh);

	std::vector<uint8_t> used(mesh.positions.size(), 0);
	for (uint32_t idx : mesh.indices) {
		if (idx < used.size()) {
			used[idx] = 1;
		}
	}

	std::vector<uint32_t> remap(mesh.positions.size(), std::numeric_limits<uint32_t>::max());
	std::vector<glm::vec3> newPos;
	std::vector<glm::vec2> newUv;
	newPos.reserve(mesh.positions.size());
	const bool hasUv = mesh.texcoords.size() == mesh.positions.size();
	if (hasUv) {
		newUv.reserve(mesh.positions.size());
	}
	for (size_t i = 0; i < mesh.positions.size(); ++i) {
		if (!used[i]) {
			continue;
		}
		remap[i] = static_cast<uint32_t>(newPos.size());
		newPos.push_back(mesh.positions[i]);
		if (hasUv) {
			newUv.push_back(mesh.texcoords[i]);
		}
	}

	if (newPos.size() == mesh.positions.size()) {
		result.ok = true;
		return result;
	}

	for (uint32_t& idx : mesh.indices) {
		if (idx >= remap.size() || remap[idx] == std::numeric_limits<uint32_t>::max()) {
			result.error = "compact hit unused index";
			return result;
		}
		idx = remap[idx];
	}
	mesh.positions = std::move(newPos);
	if (hasUv) {
		mesh.texcoords = std::move(newUv);
	} else if (!mesh.texcoords.empty()) {
		mesh.texcoords.clear();
	}
	result.ok = true;
	return result;
}

TopoResult extrudeFaces(rigkit::ecs::CMesh& mesh, const std::vector<uint32_t>& faces,
						float distance) {
	std::unordered_set<uint32_t> selected;
	std::vector<uint32_t> unique;
	TopoResult result = validateFaces(mesh, faces, selected, unique);
	if (!result.ok) {
		if (result.error == "no faces") {
			result.error = "no faces to extrude";
		} else if (result.error == "requires triangle mesh") {
			result.error = "extrude requires triangle mesh";
		}
		return result;
	}
	result.ok = false;

	const uint32_t nFaces = triangleCount(mesh);
	const bool hasUv = mesh.texcoords.size() == mesh.positions.size();
	const bool hasPal = !mesh.facePalette.empty();

	std::unordered_map<uint32_t, glm::vec3> vertNormal;
	std::unordered_map<uint64_t, EdgeUse> edges;

	for (uint32_t f : unique) {
		uint32_t i0 = 0, i1 = 0, i2 = 0;
		if (!faceVerts(mesh, f, i0, i1, i2)) {
			continue;
		}
		const glm::vec3 n =
			faceNormal(mesh.positions[i0], mesh.positions[i1], mesh.positions[i2]);
		const uint8_t pal =
			(f < mesh.facePalette.size()) ? mesh.facePalette[f] : static_cast<uint8_t>(0);
		vertNormal[i0] += n;
		vertNormal[i1] += n;
		vertNormal[i2] += n;

		auto addEdge = [&](uint32_t a, uint32_t b) {
			auto& e = edges[edgeKey(a, b)];
			e.count += 1;
			e.a = a;
			e.b = b;
			e.pal = pal;
		};
		addEdge(i0, i1);
		addEdge(i1, i2);
		addEdge(i2, i0);
	}

	if (vertNormal.empty()) {
		result.error = "no valid faces to extrude";
		return result;
	}

	rigkit::ecs::CMesh out;
	out.mode = rigkit::ecs::CMesh::Mode::Triangles;
	out.positions = mesh.positions;
	out.texcoords = mesh.texcoords;

	auto pushTri = [&](uint32_t a, uint32_t b, uint32_t c, uint8_t pal) {
		out.indices.push_back(a);
		out.indices.push_back(b);
		out.indices.push_back(c);
		if (hasPal) {
			out.facePalette.push_back(pal);
		}
	};

	for (uint32_t f = 0; f < nFaces; ++f) {
		if (selected.count(f)) {
			continue;
		}
		uint32_t i0 = 0, i1 = 0, i2 = 0;
		if (!faceVerts(mesh, f, i0, i1, i2)) {
			continue;
		}
		const uint8_t pal =
			(f < mesh.facePalette.size()) ? mesh.facePalette[f] : static_cast<uint8_t>(0);
		pushTri(i0, i1, i2, pal);
	}

	std::unordered_map<uint32_t, uint32_t> oldToNew;
	oldToNew.reserve(vertNormal.size());
	for (auto& [vi, nAcc] : vertNormal) {
		glm::vec3 n = nAcc;
		const float len = glm::length(n);
		if (len < 1e-8f) {
			n = {0.f, 1.f, 0.f};
		} else {
			n /= len;
		}
		const uint32_t ni = static_cast<uint32_t>(out.positions.size());
		out.positions.push_back(mesh.positions[vi] + n * distance);
		if (hasUv) {
			out.texcoords.push_back(mesh.texcoords[vi]);
		}
		oldToNew[vi] = ni;
	}

	for (uint32_t f : unique) {
		uint32_t i0 = 0, i1 = 0, i2 = 0;
		if (!faceVerts(mesh, f, i0, i1, i2)) {
			continue;
		}
		const auto n0 = oldToNew.find(i0);
		const auto n1 = oldToNew.find(i1);
		const auto n2 = oldToNew.find(i2);
		if (n0 == oldToNew.end() || n1 == oldToNew.end() || n2 == oldToNew.end()) {
			continue;
		}
		const uint8_t pal =
			(f < mesh.facePalette.size()) ? mesh.facePalette[f] : static_cast<uint8_t>(0);
		const uint32_t capFace = static_cast<uint32_t>(out.indices.size() / 3);
		pushTri(n0->second, n1->second, n2->second, pal);
		result.newFaces.push_back(capFace);
	}

	for (const auto& [key, use] : edges) {
		(void)key;
		if (use.count != 1) {
			continue;
		}
		const auto na = oldToNew.find(use.a);
		const auto nb = oldToNew.find(use.b);
		if (na == oldToNew.end() || nb == oldToNew.end()) {
			continue;
		}
		pushTri(use.a, use.b, nb->second, use.pal);
		pushTri(use.a, nb->second, na->second, use.pal);
	}

	mesh = std::move(out);
	const auto compact = compactVertices(mesh);
	if (!compact.ok) {
		result.error = compact.error;
		result.newFaces.clear();
		return result;
	}
	result.ok = true;
	return result;
}

TopoResult extrudeFacesSeparate(rigkit::ecs::CMesh& mesh, const std::vector<uint32_t>& faces,
								float distance) {
	std::unordered_set<uint32_t> selected;
	std::vector<uint32_t> unique;
	TopoResult result = validateFaces(mesh, faces, selected, unique);
	if (!result.ok) {
		if (result.error == "no faces") {
			result.error = "no faces to extrude";
		} else if (result.error == "requires triangle mesh") {
			result.error = "extrude requires triangle mesh";
		}
		return result;
	}
	result.ok = false;

	const uint32_t nFaces = triangleCount(mesh);
	const bool hasUv = mesh.texcoords.size() == mesh.positions.size();
	const bool hasPal = !mesh.facePalette.empty();

	rigkit::ecs::CMesh out;
	out.mode = rigkit::ecs::CMesh::Mode::Triangles;
	out.positions = mesh.positions;
	out.texcoords = mesh.texcoords;

	auto pushTri = [&](uint32_t a, uint32_t b, uint32_t c, uint8_t pal) {
		out.indices.push_back(a);
		out.indices.push_back(b);
		out.indices.push_back(c);
		if (hasPal) {
			out.facePalette.push_back(pal);
		}
	};

	for (uint32_t f = 0; f < nFaces; ++f) {
		if (selected.count(f)) {
			continue;
		}
		uint32_t i0 = 0, i1 = 0, i2 = 0;
		if (!faceVerts(mesh, f, i0, i1, i2)) {
			continue;
		}
		const uint8_t pal =
			(f < mesh.facePalette.size()) ? mesh.facePalette[f] : static_cast<uint8_t>(0);
		pushTri(i0, i1, i2, pal);
	}

	for (uint32_t f : unique) {
		uint32_t i0 = 0, i1 = 0, i2 = 0;
		if (!faceVerts(mesh, f, i0, i1, i2)) {
			continue;
		}
		const glm::vec3& p0 = mesh.positions[i0];
		const glm::vec3& p1 = mesh.positions[i1];
		const glm::vec3& p2 = mesh.positions[i2];
		const glm::vec3 n = faceNormal(p0, p1, p2);
		const glm::vec3 offset = n * distance;
		const uint8_t pal =
			(f < mesh.facePalette.size()) ? mesh.facePalette[f] : static_cast<uint8_t>(0);

		const uint32_t n0 = static_cast<uint32_t>(out.positions.size());
		out.positions.push_back(p0 + offset);
		out.positions.push_back(p1 + offset);
		out.positions.push_back(p2 + offset);
		if (hasUv) {
			out.texcoords.push_back(mesh.texcoords[i0]);
			out.texcoords.push_back(mesh.texcoords[i1]);
			out.texcoords.push_back(mesh.texcoords[i2]);
		}
		const uint32_t n1 = n0 + 1;
		const uint32_t n2 = n0 + 2;

		pushTri(i0, i1, n1, pal);
		pushTri(i0, n1, n0, pal);
		pushTri(i1, i2, n2, pal);
		pushTri(i1, n2, n1, pal);
		pushTri(i2, i0, n0, pal);
		pushTri(i2, n0, n2, pal);

		const uint32_t capFace = static_cast<uint32_t>(out.indices.size() / 3);
		pushTri(n0, n1, n2, pal);
		result.newFaces.push_back(capFace);
	}

	mesh = std::move(out);
	const auto compact = compactVertices(mesh);
	if (!compact.ok) {
		result.error = compact.error;
		result.newFaces.clear();
		return result;
	}
	result.ok = true;
	return result;
}

TopoResult insetFaces(rigkit::ecs::CMesh& mesh, const std::vector<uint32_t>& faces, float amount) {
	std::unordered_set<uint32_t> selected;
	std::vector<uint32_t> unique;
	TopoResult result = validateFaces(mesh, faces, selected, unique);
	if (!result.ok) {
		if (result.error == "no faces") {
			result.error = "no faces to inset";
		} else if (result.error == "requires triangle mesh") {
			result.error = "inset requires triangle mesh";
		}
		return result;
	}
	result.ok = false;

	const float t = std::clamp(amount, 0.001f, 0.95f);
	const uint32_t nFaces = triangleCount(mesh);
	const bool hasUv = mesh.texcoords.size() == mesh.positions.size();
	const bool hasPal = !mesh.facePalette.empty();

	struct Acc {
		glm::vec3 pos{0.f};
		glm::vec2 uv{0.f};
		int count = 0;
	};
	std::unordered_map<uint32_t, Acc> insetAcc;
	std::unordered_map<uint64_t, EdgeUse> edges;

	for (uint32_t f : unique) {
		uint32_t i0 = 0, i1 = 0, i2 = 0;
		if (!faceVerts(mesh, f, i0, i1, i2)) {
			continue;
		}
		const glm::vec3 c =
			(mesh.positions[i0] + mesh.positions[i1] + mesh.positions[i2]) * (1.f / 3.f);
		glm::vec2 cuv{0.f};
		if (hasUv) {
			cuv = (mesh.texcoords[i0] + mesh.texcoords[i1] + mesh.texcoords[i2]) * (1.f / 3.f);
		}
		const uint8_t pal =
			(f < mesh.facePalette.size()) ? mesh.facePalette[f] : static_cast<uint8_t>(0);

		auto accumulate = [&](uint32_t vi) {
			auto& a = insetAcc[vi];
			a.pos += glm::mix(mesh.positions[vi], c, t);
			if (hasUv) {
				a.uv += glm::mix(mesh.texcoords[vi], cuv, t);
			}
			a.count += 1;
		};
		accumulate(i0);
		accumulate(i1);
		accumulate(i2);

		auto addEdge = [&](uint32_t a, uint32_t b) {
			auto& e = edges[edgeKey(a, b)];
			e.count += 1;
			e.a = a;
			e.b = b;
			e.pal = pal;
		};
		addEdge(i0, i1);
		addEdge(i1, i2);
		addEdge(i2, i0);
	}

	if (insetAcc.empty()) {
		result.error = "no valid faces to inset";
		return result;
	}

	rigkit::ecs::CMesh out;
	out.mode = rigkit::ecs::CMesh::Mode::Triangles;
	out.positions = mesh.positions;
	out.texcoords = mesh.texcoords;

	auto pushTri = [&](uint32_t a, uint32_t b, uint32_t c, uint8_t pal) {
		out.indices.push_back(a);
		out.indices.push_back(b);
		out.indices.push_back(c);
		if (hasPal) {
			out.facePalette.push_back(pal);
		}
	};

	for (uint32_t f = 0; f < nFaces; ++f) {
		if (selected.count(f)) {
			continue;
		}
		uint32_t i0 = 0, i1 = 0, i2 = 0;
		if (!faceVerts(mesh, f, i0, i1, i2)) {
			continue;
		}
		const uint8_t pal =
			(f < mesh.facePalette.size()) ? mesh.facePalette[f] : static_cast<uint8_t>(0);
		pushTri(i0, i1, i2, pal);
	}

	std::unordered_map<uint32_t, uint32_t> oldToNew;
	oldToNew.reserve(insetAcc.size());
	for (auto& [vi, acc] : insetAcc) {
		const float inv = 1.f / static_cast<float>(acc.count);
		const uint32_t ni = static_cast<uint32_t>(out.positions.size());
		out.positions.push_back(acc.pos * inv);
		if (hasUv) {
			out.texcoords.push_back(acc.uv * inv);
		}
		oldToNew[vi] = ni;
	}

	for (uint32_t f : unique) {
		uint32_t i0 = 0, i1 = 0, i2 = 0;
		if (!faceVerts(mesh, f, i0, i1, i2)) {
			continue;
		}
		const auto n0 = oldToNew.find(i0);
		const auto n1 = oldToNew.find(i1);
		const auto n2 = oldToNew.find(i2);
		if (n0 == oldToNew.end() || n1 == oldToNew.end() || n2 == oldToNew.end()) {
			continue;
		}
		const uint8_t pal =
			(f < mesh.facePalette.size()) ? mesh.facePalette[f] : static_cast<uint8_t>(0);
		const uint32_t capFace = static_cast<uint32_t>(out.indices.size() / 3);
		pushTri(n0->second, n1->second, n2->second, pal);
		result.newFaces.push_back(capFace);
	}

	for (const auto& [key, use] : edges) {
		(void)key;
		if (use.count != 1) {
			continue;
		}
		const auto na = oldToNew.find(use.a);
		const auto nb = oldToNew.find(use.b);
		if (na == oldToNew.end() || nb == oldToNew.end()) {
			continue;
		}
		pushTri(use.a, use.b, nb->second, use.pal);
		pushTri(use.a, nb->second, na->second, use.pal);
	}

	mesh = std::move(out);
	const auto compact = compactVertices(mesh);
	if (!compact.ok) {
		result.error = compact.error;
		result.newFaces.clear();
		return result;
	}
	result.ok = true;
	return result;
}

TopoResult deleteFaces(rigkit::ecs::CMesh& mesh, const std::vector<uint32_t>& faces) {
	std::unordered_set<uint32_t> selected;
	std::vector<uint32_t> unique;
	TopoResult result = validateFaces(mesh, faces, selected, unique);
	if (!result.ok) {
		if (result.error == "no faces") {
			result.error = "no faces to delete";
		} else if (result.error == "requires triangle mesh") {
			result.error = "delete requires triangle mesh";
		}
		return result;
	}
	(void)unique;
	result.ok = false;

	const uint32_t nFaces = triangleCount(mesh);
	rigkit::ecs::CMesh out;
	out.mode = rigkit::ecs::CMesh::Mode::Triangles;
	out.positions = mesh.positions;
	out.texcoords = mesh.texcoords;
	const bool hasPal = !mesh.facePalette.empty();

	for (uint32_t f = 0; f < nFaces; ++f) {
		if (selected.count(f)) {
			continue;
		}
		uint32_t i0 = 0, i1 = 0, i2 = 0;
		if (!faceVerts(mesh, f, i0, i1, i2)) {
			continue;
		}
		out.indices.push_back(i0);
		out.indices.push_back(i1);
		out.indices.push_back(i2);
		if (hasPal) {
			out.facePalette.push_back(
				(f < mesh.facePalette.size()) ? mesh.facePalette[f] : static_cast<uint8_t>(0));
		}
	}

	mesh = std::move(out);
	const auto compact = compactVertices(mesh);
	if (!compact.ok) {
		result.error = compact.error;
		return result;
	}
	result.ok = true;
	return result;
}

} // namespace meshEdit
} // namespace rig
