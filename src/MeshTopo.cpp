#include "MeshTopo.h"

#include "MeshFaces.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>
#include <unordered_set>

namespace rig {
namespace meshEdit {
namespace {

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

uint8_t facePal(const rigkit::ecs::CMesh& mesh, uint32_t face) {
	return (face < mesh.facePalette.size()) ? mesh.facePalette[face] : static_cast<uint8_t>(0);
}

glm::vec4 faceCol(const rigkit::ecs::CMesh& mesh, uint32_t face) {
	if (face < mesh.faceColors.size()) {
		return mesh.faceColors[face];
	}
	return {1.f, 1.f, 1.f, 1.f};
}

TopoResult validateFaces(const rigkit::ecs::CMesh& mesh, const std::vector<uint32_t>& faces,
						 std::unordered_set<uint32_t>& selectedOut,
						 std::vector<uint32_t>& uniqueOut) {
	TopoResult result;
	if (mesh.mode != rigkit::ecs::CMesh::Mode::Triangles) {
		result.error = "requires triangle mesh";
		return result;
	}
	const uint32_t nFaces = rigkit::ecs::meshFaceCount(mesh);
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

void copyFace(rigkit::ecs::CMesh& out, const rigkit::ecs::CMesh& src, uint32_t face) {
	uint32_t begin = 0, count = 0;
	if (!rigkit::ecs::meshFaceRange(src, face, begin, count)) {
		return;
	}
	for (uint32_t c = 0; c < count; ++c) {
		out.loops.push_back(rigkit::ecs::meshFaceCorner(src, face, c));
	}
	out.loopSizes.push_back(count);
	if (!src.facePalette.empty()) {
		out.facePalette.push_back(facePal(src, face));
	}
	if (!src.faceColors.empty()) {
		out.faceColors.push_back(faceCol(src, face));
	}
}

void pushLoop(rigkit::ecs::CMesh& out, const std::vector<uint32_t>& verts, uint8_t pal,
			  const glm::vec4& col, bool hasPal, bool hasCol) {
	if (verts.size() < 3) {
		return;
	}
	out.loops.insert(out.loops.end(), verts.begin(), verts.end());
	out.loopSizes.push_back(static_cast<uint32_t>(verts.size()));
	if (hasPal) {
		out.facePalette.push_back(pal);
	}
	if (hasCol) {
		out.faceColors.push_back(col);
	}
}

void finish(rigkit::ecs::CMesh& mesh) {
	rigkit::ecs::meshTriangulate(mesh);
}

} // namespace

TopoResult compactVertices(rigkit::ecs::CMesh& mesh) {
	TopoResult result;
	if (mesh.positions.empty()) {
		result.ok = true;
		return result;
	}
	if (mesh.indices.empty() && mesh.loops.empty() &&
		mesh.mode == rigkit::ecs::CMesh::Mode::Triangles) {
		const uint32_t n = static_cast<uint32_t>(mesh.positions.size());
		mesh.indices.resize(n);
		for (uint32_t i = 0; i < n; ++i) {
			mesh.indices[i] = i;
		}
	}

	std::vector<uint8_t> used(mesh.positions.size(), 0);
	for (uint32_t idx : mesh.indices) {
		if (idx < used.size()) {
			used[idx] = 1;
		}
	}
	for (uint32_t idx : mesh.loops) {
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
	for (uint32_t& idx : mesh.loops) {
		if (idx >= remap.size() || remap[idx] == std::numeric_limits<uint32_t>::max()) {
			result.error = "compact hit unused loop index";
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
	rigkit::ecs::meshEnsureLoops(mesh);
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

	const uint32_t nFaces = rigkit::ecs::meshFaceCount(mesh);
	const bool hasUv = mesh.texcoords.size() == mesh.positions.size();
	const bool hasPal = !mesh.facePalette.empty();
	const bool hasCol = !mesh.faceColors.empty();

	std::unordered_map<uint32_t, glm::vec3> vertNormal;
	std::unordered_map<uint64_t, EdgeUse> edges;

	for (uint32_t f : unique) {
		uint32_t begin = 0, count = 0;
		if (!rigkit::ecs::meshFaceRange(mesh, f, begin, count)) {
			continue;
		}
		const glm::vec3 n = rigkit::ecs::meshFaceNormal(mesh, f);
		const uint8_t pal = facePal(mesh, f);
		for (uint32_t c = 0; c < count; ++c) {
			const uint32_t a = rigkit::ecs::meshFaceCorner(mesh, f, c);
			const uint32_t b = rigkit::ecs::meshFaceCorner(mesh, f, (c + 1) % count);
			vertNormal[a] += n;
			auto& e = edges[edgeKey(a, b)];
			e.count += 1;
			e.a = a;
			e.b = b;
			e.pal = pal;
		}
	}

	if (vertNormal.empty()) {
		result.error = "no valid faces to extrude";
		return result;
	}

	rigkit::ecs::CMesh out;
	out.mode = rigkit::ecs::CMesh::Mode::Triangles;
	out.positions = mesh.positions;
	out.texcoords = mesh.texcoords;

	for (uint32_t f = 0; f < nFaces; ++f) {
		if (!selected.count(f)) {
			copyFace(out, mesh, f);
		}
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
		uint32_t begin = 0, count = 0;
		if (!rigkit::ecs::meshFaceRange(mesh, f, begin, count)) {
			continue;
		}
		std::vector<uint32_t> cap;
		cap.reserve(count);
		bool ok = true;
		for (uint32_t c = 0; c < count; ++c) {
			const auto it = oldToNew.find(rigkit::ecs::meshFaceCorner(mesh, f, c));
			if (it == oldToNew.end()) {
				ok = false;
				break;
			}
			cap.push_back(it->second);
		}
		if (!ok) {
			continue;
		}
		result.newFaces.push_back(static_cast<uint32_t>(out.loopSizes.size()));
		pushLoop(out, cap, facePal(mesh, f), faceCol(mesh, f), hasPal, hasCol);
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
		pushLoop(out, {use.a, use.b, nb->second, na->second}, use.pal, {1.f, 1.f, 1.f, 1.f}, hasPal,
				 hasCol);
	}

	mesh = std::move(out);
	finish(mesh);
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
	rigkit::ecs::meshEnsureLoops(mesh);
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

	const uint32_t nFaces = rigkit::ecs::meshFaceCount(mesh);
	const bool hasUv = mesh.texcoords.size() == mesh.positions.size();
	const bool hasPal = !mesh.facePalette.empty();
	const bool hasCol = !mesh.faceColors.empty();

	rigkit::ecs::CMesh out;
	out.mode = rigkit::ecs::CMesh::Mode::Triangles;
	out.positions = mesh.positions;
	out.texcoords = mesh.texcoords;

	for (uint32_t f = 0; f < nFaces; ++f) {
		if (!selected.count(f)) {
			copyFace(out, mesh, f);
		}
	}

	for (uint32_t f : unique) {
		uint32_t begin = 0, count = 0;
		if (!rigkit::ecs::meshFaceRange(mesh, f, begin, count)) {
			continue;
		}
		const glm::vec3 n = rigkit::ecs::meshFaceNormal(mesh, f);
		const glm::vec3 offset = n * distance;
		const uint8_t pal = facePal(mesh, f);
		const glm::vec4 col = faceCol(mesh, f);
		std::vector<uint32_t> cap;
		cap.reserve(count);
		std::vector<uint32_t> oldV;
		oldV.reserve(count);
		for (uint32_t c = 0; c < count; ++c) {
			oldV.push_back(rigkit::ecs::meshFaceCorner(mesh, f, c));
		}
		for (uint32_t vi : oldV) {
			const uint32_t ni = static_cast<uint32_t>(out.positions.size());
			out.positions.push_back(mesh.positions[vi] + offset);
			if (hasUv) {
				out.texcoords.push_back(mesh.texcoords[vi]);
			}
			cap.push_back(ni);
		}
		for (uint32_t c = 0; c < count; ++c) {
			const uint32_t a = oldV[c];
			const uint32_t b = oldV[(c + 1) % count];
			pushLoop(out, {a, b, cap[(c + 1) % count], cap[c]}, pal, col, hasPal, hasCol);
		}
		result.newFaces.push_back(static_cast<uint32_t>(out.loopSizes.size()));
		pushLoop(out, cap, pal, col, hasPal, hasCol);
	}

	mesh = std::move(out);
	finish(mesh);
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
	rigkit::ecs::meshEnsureLoops(mesh);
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
	const uint32_t nFaces = rigkit::ecs::meshFaceCount(mesh);
	const bool hasUv = mesh.texcoords.size() == mesh.positions.size();
	const bool hasPal = !mesh.facePalette.empty();
	const bool hasCol = !mesh.faceColors.empty();

	struct Acc {
		glm::vec3 pos{0.f};
		glm::vec2 uv{0.f};
		int count = 0;
	};
	std::unordered_map<uint32_t, Acc> insetAcc;
	std::unordered_map<uint64_t, EdgeUse> edges;

	for (uint32_t f : unique) {
		uint32_t begin = 0, count = 0;
		if (!rigkit::ecs::meshFaceRange(mesh, f, begin, count)) {
			continue;
		}
		glm::vec3 c{0.f};
		glm::vec2 cuv{0.f};
		for (uint32_t k = 0; k < count; ++k) {
			const uint32_t vi = rigkit::ecs::meshFaceCorner(mesh, f, k);
			c += mesh.positions[vi];
			if (hasUv) {
				cuv += mesh.texcoords[vi];
			}
		}
		const float inv = 1.f / static_cast<float>(count);
		c *= inv;
		cuv *= inv;
		const uint8_t pal = facePal(mesh, f);
		for (uint32_t k = 0; k < count; ++k) {
			const uint32_t a = rigkit::ecs::meshFaceCorner(mesh, f, k);
			const uint32_t b = rigkit::ecs::meshFaceCorner(mesh, f, (k + 1) % count);
			auto& acc = insetAcc[a];
			acc.pos += glm::mix(mesh.positions[a], c, t);
			if (hasUv) {
				acc.uv += glm::mix(mesh.texcoords[a], cuv, t);
			}
			acc.count += 1;
			auto& e = edges[edgeKey(a, b)];
			e.count += 1;
			e.a = a;
			e.b = b;
			e.pal = pal;
		}
	}

	if (insetAcc.empty()) {
		result.error = "no valid faces to inset";
		return result;
	}

	rigkit::ecs::CMesh out;
	out.mode = rigkit::ecs::CMesh::Mode::Triangles;
	out.positions = mesh.positions;
	out.texcoords = mesh.texcoords;

	for (uint32_t f = 0; f < nFaces; ++f) {
		if (!selected.count(f)) {
			copyFace(out, mesh, f);
		}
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
		uint32_t begin = 0, count = 0;
		if (!rigkit::ecs::meshFaceRange(mesh, f, begin, count)) {
			continue;
		}
		std::vector<uint32_t> cap;
		cap.reserve(count);
		bool ok = true;
		for (uint32_t k = 0; k < count; ++k) {
			const auto it = oldToNew.find(rigkit::ecs::meshFaceCorner(mesh, f, k));
			if (it == oldToNew.end()) {
				ok = false;
				break;
			}
			cap.push_back(it->second);
		}
		if (!ok) {
			continue;
		}
		result.newFaces.push_back(static_cast<uint32_t>(out.loopSizes.size()));
		pushLoop(out, cap, facePal(mesh, f), faceCol(mesh, f), hasPal, hasCol);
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
		pushLoop(out, {use.a, use.b, nb->second, na->second}, use.pal, {1.f, 1.f, 1.f, 1.f}, hasPal,
				 hasCol);
	}

	mesh = std::move(out);
	finish(mesh);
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
	rigkit::ecs::meshEnsureLoops(mesh);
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

	const uint32_t nFaces = rigkit::ecs::meshFaceCount(mesh);
	rigkit::ecs::CMesh out;
	out.mode = rigkit::ecs::CMesh::Mode::Triangles;
	out.positions = mesh.positions;
	out.texcoords = mesh.texcoords;

	for (uint32_t f = 0; f < nFaces; ++f) {
		if (!selected.count(f)) {
			copyFace(out, mesh, f);
		}
	}

	mesh = std::move(out);
	finish(mesh);
	const auto compact = compactVertices(mesh);
	if (!compact.ok) {
		result.error = compact.error;
		return result;
	}
	result.ok = true;
	return result;
}

TopoResult subdivideFaces(rigkit::ecs::CMesh& mesh, const std::vector<uint32_t>& faces) {
	rigkit::ecs::meshEnsureLoops(mesh);
	std::unordered_set<uint32_t> selected;
	std::vector<uint32_t> unique;
	TopoResult result = validateFaces(mesh, faces, selected, unique);
	if (!result.ok) {
		if (result.error == "no faces") {
			result.error = "no faces to subdivide";
		} else if (result.error == "requires triangle mesh") {
			result.error = "subdivide requires triangle mesh";
		}
		return result;
	}
	result.ok = false;
	(void)unique;

	const uint32_t nFaces = rigkit::ecs::meshFaceCount(mesh);
	const bool hasUv = mesh.texcoords.size() == mesh.positions.size();
	const bool hasPal = !mesh.facePalette.empty();
	const bool hasCol = !mesh.faceColors.empty();

	rigkit::ecs::CMesh out;
	out.mode = rigkit::ecs::CMesh::Mode::Triangles;
	out.positions = mesh.positions;
	out.texcoords = mesh.texcoords;

	std::unordered_map<uint64_t, uint32_t> midOf;
	auto midpoint = [&](uint32_t a, uint32_t b) -> uint32_t {
		const uint64_t key = edgeKey(a, b);
		const auto it = midOf.find(key);
		if (it != midOf.end()) {
			return it->second;
		}
		const uint32_t ni = static_cast<uint32_t>(out.positions.size());
		out.positions.push_back(0.5f * (mesh.positions[a] + mesh.positions[b]));
		if (hasUv) {
			out.texcoords.push_back(0.5f * (mesh.texcoords[a] + mesh.texcoords[b]));
		}
		midOf[key] = ni;
		return ni;
	};

	for (uint32_t f = 0; f < nFaces; ++f) {
		if (!selected.count(f)) {
			copyFace(out, mesh, f);
			continue;
		}
		uint32_t begin = 0, count = 0;
		if (!rigkit::ecs::meshFaceRange(mesh, f, begin, count)) {
			continue;
		}
		std::vector<uint32_t> ring(count);
		std::vector<uint32_t> mids(count);
		glm::vec3 centroid{0.f};
		glm::vec2 cuv{0.f};
		for (uint32_t k = 0; k < count; ++k) {
			ring[k] = rigkit::ecs::meshFaceCorner(mesh, f, k);
			centroid += mesh.positions[ring[k]];
			if (hasUv) {
				cuv += mesh.texcoords[ring[k]];
			}
		}
		centroid /= static_cast<float>(count);
		cuv /= static_cast<float>(count);
		const uint32_t ci = static_cast<uint32_t>(out.positions.size());
		out.positions.push_back(centroid);
		if (hasUv) {
			out.texcoords.push_back(cuv);
		}
		for (uint32_t k = 0; k < count; ++k) {
			mids[k] = midpoint(ring[k], ring[(k + 1) % count]);
		}
		const uint8_t pal = facePal(mesh, f);
		const glm::vec4 col = faceCol(mesh, f);
		for (uint32_t k = 0; k < count; ++k) {
			const uint32_t prevMid = mids[(k + count - 1) % count];
			result.newFaces.push_back(static_cast<uint32_t>(out.loopSizes.size()));
			pushLoop(out, {ring[k], mids[k], ci, prevMid}, pal, col, hasPal, hasCol);
		}
	}

	mesh = std::move(out);
	finish(mesh);
	const auto compact = compactVertices(mesh);
	if (!compact.ok) {
		result.error = compact.error;
		result.newFaces.clear();
		return result;
	}
	result.ok = true;
	return result;
}

} // namespace meshEdit
} // namespace rig
