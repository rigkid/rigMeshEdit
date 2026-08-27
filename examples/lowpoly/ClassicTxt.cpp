#include "ClassicTxt.h"

#include "packs/rigComponent/src/CDrawStyle.h"
#include "packs/rigComponent/src/CMesh.h"
#include "packs/rigComponent/src/CTransform.h"
#include "packs/rigComponent/src/MeshFaces.h"
#include "packs/rigComponent/src/rig.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace classic_txt {
namespace {

constexpr int kTexW = 128;
constexpr int kTexH = 120;
constexpr float kUvUnit = 8.f; // classic .txt UV unit to texels

void skipWs(const std::string& s, size_t& i) {
	while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) {
		++i;
	}
}

bool startsWith(const std::string& s, size_t i, const char* lit) {
	for (size_t k = 0; lit[k]; ++k) {
		if (i + k >= s.size() || s[i + k] != lit[k]) {
			return false;
		}
	}
	return true;
}

bool parseNumber(const std::string& s, size_t& i, float& out) {
	skipWs(s, i);
	char* end = nullptr;
	const char* start = s.c_str() + i;
	out = std::strtof(start, &end);
	if (end == start) {
		return false;
	}
	i = static_cast<size_t>(end - s.c_str());
	return true;
}

bool parseInt(const std::string& s, size_t& i, int& out) {
	float f = 0.f;
	if (!parseNumber(s, i, f)) {
		return false;
	}
	out = static_cast<int>(f);
	return true;
}

/// Content inside matching `{...}` starting at `i` on `{`. Advances `i` past close.
bool braceContent(const std::string& s, size_t& i, std::string& out) {
	skipWs(s, i);
	if (i >= s.size() || s[i] != '{') {
		return false;
	}
	const size_t open = i;
	int depth = 0;
	for (; i < s.size(); ++i) {
		if (s[i] == '{') {
			++depth;
		} else if (s[i] == '}') {
			--depth;
			if (depth == 0) {
				out = s.substr(open + 1, i - open - 1);
				++i;
				return true;
			}
		}
	}
	return false;
}

bool parseVec3(const std::string& s, size_t& i, glm::vec3& out) {
	std::string inner;
	if (!braceContent(s, i, inner)) {
		return false;
	}
	size_t j = 0;
	float x = 0.f, y = 0.f, z = 0.f;
	if (!parseNumber(inner, j, x)) {
		return false;
	}
	skipWs(inner, j);
	if (j < inner.size() && inner[j] == ',') {
		++j;
	}
	if (!parseNumber(inner, j, y)) {
		return false;
	}
	skipWs(inner, j);
	if (j < inner.size() && inner[j] == ',') {
		++j;
	}
	if (!parseNumber(inner, j, z)) {
		return false;
	}
	out = {x, y, z};
	return true;
}

bool parseQuoted(const std::string& s, size_t& i, std::string& out) {
	skipWs(s, i);
	if (i >= s.size()) {
		return false;
	}
	const char q = s[i];
	if (q != '\'' && q != '"') {
		return false;
	}
	++i;
	const size_t start = i;
	while (i < s.size() && s[i] != q) {
		++i;
	}
	if (i >= s.size()) {
		return false;
	}
	out = s.substr(start, i - start);
	++i;
	return true;
}

bool parseFace(const std::string& faceStr, Face& out) {
	out = {};
	size_t i = 0;
	skipWs(faceStr, i);
	// Leading vertex indices until a key `c=` / `uv=` / flag.
	while (i < faceStr.size()) {
		skipWs(faceStr, i);
		if (i >= faceStr.size()) {
			break;
		}
		if (std::isalpha(static_cast<unsigned char>(faceStr[i]))) {
			break;
		}
		int idx = 0;
		if (!parseInt(faceStr, i, idx)) {
			break;
		}
		if (idx < 1) {
			return false;
		}
		out.indices.push_back(static_cast<uint32_t>(idx - 1));
		skipWs(faceStr, i);
		if (i < faceStr.size() && faceStr[i] == ',') {
			++i;
		}
	}
	if (out.indices.size() < 3) {
		return false;
	}

	while (i < faceStr.size()) {
		skipWs(faceStr, i);
		if (i >= faceStr.size()) {
			break;
		}
		if (startsWith(faceStr, i, "c=")) {
			i += 2;
			int c = 0;
			if (!parseInt(faceStr, i, c)) {
				return false;
			}
			out.color = static_cast<uint8_t>(c & 15);
		} else if (startsWith(faceStr, i, "uv=")) {
			i += 3;
			std::string uvInner;
			if (!braceContent(faceStr, i, uvInner)) {
				return false;
			}
			size_t u = 0;
			while (u < uvInner.size()) {
				float a = 0.f, b = 0.f;
				if (!parseNumber(uvInner, u, a)) {
					break;
				}
				skipWs(uvInner, u);
				if (u < uvInner.size() && uvInner[u] == ',') {
					++u;
				}
				if (!parseNumber(uvInner, u, b)) {
					break;
				}
				out.uvs.push_back({a, b});
				skipWs(uvInner, u);
				if (u < uvInner.size() && uvInner[u] == ',') {
					++u;
				}
			}
		} else if (startsWith(faceStr, i, "dbl=")) {
			i += 4;
			int v = 0;
			parseInt(faceStr, i, v);
			out.dbl = v != 0;
		} else if (startsWith(faceStr, i, "notex=")) {
			i += 6;
			int v = 0;
			parseInt(faceStr, i, v);
			out.notex = v != 0;
		} else if (startsWith(faceStr, i, "noshade=") || startsWith(faceStr, i, "prio=")) {
			while (i < faceStr.size() && faceStr[i] != ',' &&
				   !std::isspace(static_cast<unsigned char>(faceStr[i]))) {
				++i;
			}
		} else {
			++i;
			continue;
		}
		skipWs(faceStr, i);
		if (i < faceStr.size() && faceStr[i] == ',') {
			++i;
		}
	}
	return true;
}

bool parseMeshTable(const std::string& body, Mesh& out) {
	out = {};
	size_t i = 0;
	while (i < body.size()) {
		skipWs(body, i);
		if (i >= body.size()) {
			break;
		}
		if (startsWith(body, i, "name")) {
			i += 4;
			skipWs(body, i);
			if (i < body.size() && body[i] == '=') {
				++i;
			}
			if (!parseQuoted(body, i, out.name)) {
				return false;
			}
		} else if (startsWith(body, i, "pos")) {
			i += 3;
			skipWs(body, i);
			if (i < body.size() && body[i] == '=') {
				++i;
			}
			if (!parseVec3(body, i, out.position)) {
				return false;
			}
		} else if (startsWith(body, i, "rot")) {
			i += 3;
			skipWs(body, i);
			if (i < body.size() && body[i] == '=') {
				++i;
			}
			if (!parseVec3(body, i, out.rotation)) {
				return false;
			}
		} else if (startsWith(body, i, "v")) {
			i += 1;
			skipWs(body, i);
			if (i < body.size() && body[i] == '=') {
				++i;
			}
			std::string vInner;
			if (!braceContent(body, i, vInner)) {
				return false;
			}
			size_t v = 0;
			while (v < vInner.size()) {
				skipWs(vInner, v);
				if (v >= vInner.size()) {
					break;
				}
				glm::vec3 p{};
				if (!parseVec3(vInner, v, p)) {
					break;
				}
				out.vertices.push_back(p);
				skipWs(vInner, v);
				if (v < vInner.size() && vInner[v] == ',') {
					++v;
				}
			}
		} else if (startsWith(body, i, "f")) {
			i += 1;
			skipWs(body, i);
			if (i < body.size() && body[i] == '=') {
				++i;
			}
			std::string fInner;
			if (!braceContent(body, i, fInner)) {
				return false;
			}
			size_t f = 0;
			while (f < fInner.size()) {
				skipWs(fInner, f);
				if (f >= fInner.size()) {
					break;
				}
				std::string faceBody;
				if (!braceContent(fInner, f, faceBody)) {
					break;
				}
				Face face;
				if (!parseFace(faceBody, face)) {
					return false;
				}
				out.faces.push_back(std::move(face));
				skipWs(fInner, f);
				if (f < fInner.size() && fInner[f] == ',') {
					++f;
				}
			}
		} else {
			++i;
		}
		skipWs(body, i);
		if (i < body.size() && body[i] == ',') {
			++i;
		}
	}
	return !out.vertices.empty() && !out.faces.empty();
}

std::vector<std::string> splitTopTables(const std::string& tablesInner) {
	std::vector<std::string> out;
	size_t i = 0;
	while (i < tablesInner.size()) {
		skipWs(tablesInner, i);
		if (i >= tablesInner.size()) {
			break;
		}
		if (tablesInner[i] != '{') {
			++i;
			continue;
		}
		std::string inner;
		const size_t start = i;
		if (!braceContent(tablesInner, i, inner)) {
			break;
		}
		(void)inner;
		out.push_back(tablesInner.substr(start, i - start));
		skipWs(tablesInner, i);
		if (i < tablesInner.size() && tablesInner[i] == ',') {
			++i;
		}
	}
	return out;
}

char hexDigit(uint8_t v) {
	const uint8_t n = v & 15;
	return static_cast<char>(n < 10 ? ('0' + n) : ('a' + (n - 10)));
}

int fromHex(char c) {
	if (c >= '0' && c <= '9') {
		return c - '0';
	}
	if (c >= 'a' && c <= 'f') {
		return 10 + (c - 'a');
	}
	if (c >= 'A' && c <= 'F') {
		return 10 + (c - 'A');
	}
	return -1;
}

std::string formatFloat(float v) {
	char buf[64];
	std::snprintf(buf, sizeof(buf), "%g", static_cast<double>(v));
	return buf;
}

} // namespace

IoResult load(const std::string& path, Model& out) {
	IoResult r;
	std::ifstream in(path, std::ios::binary);
	if (!in) {
		r.error = "cannot open: " + path;
		return r;
	}
	std::ostringstream ss;
	ss << in.rdbuf();
	const std::string text = ss.str();
	if (text.empty()) {
		r.error = "empty file";
		return r;
	}

	const size_t nl = text.find('\n');
	if (nl == std::string::npos) {
		r.error = "missing header newline";
		return r;
	}
	const std::string header = text.substr(0, nl);
	std::vector<std::string> fields;
	{
		size_t start = 0;
		for (int n = 0; n < 5; ++n) {
			const size_t semi = header.find(';', start);
			if (semi == std::string::npos) {
				fields.push_back(header.substr(start));
				break;
			}
			fields.push_back(header.substr(start, semi - start));
			start = semi + 1;
		}
	}
	if (fields.size() != 5 || fields[0] != "picocad") {
		r.error = "expected picocad;name;zoom;bg;alpha header";
		return r;
	}

	out = {};
	out.name = fields[1];
	out.zoom = std::atoi(fields[2].c_str());
	out.background = std::atoi(fields[3].c_str()) & 15;
	out.alpha = std::atoi(fields[4].c_str()) & 15;
	out.texW = kTexW;
	out.texH = kTexH;

	const size_t pct = text.rfind('%');
	if (pct == std::string::npos || pct <= nl) {
		r.error = "missing % before texture footer";
		return r;
	}

	std::string meshSection = text.substr(nl + 1, pct - (nl + 1));
	// Trim trailing whitespace / optional closing `}` before `%`
	while (!meshSection.empty() && std::isspace(static_cast<unsigned char>(meshSection.back()))) {
		meshSection.pop_back();
	}
	size_t ms = 0;
	skipWs(meshSection, ms);
	std::string tablesInner;
	if (ms < meshSection.size() && meshSection[ms] == '{') {
		if (!braceContent(meshSection, ms, tablesInner)) {
			r.error = "malformed mesh table";
			return r;
		}
	} else {
		tablesInner = meshSection;
	}

	for (const auto& table : splitTopTables(tablesInner)) {
		size_t t = 0;
		std::string body;
		if (!braceContent(table, t, body)) {
			r.error = "malformed mesh";
			return r;
		}
		Mesh mesh;
		if (!parseMeshTable(body, mesh)) {
			r.error = "failed to parse mesh '" + mesh.name + "'";
			return r;
		}
		out.meshes.push_back(std::move(mesh));
	}
	if (out.meshes.empty()) {
		r.warning = "no meshes in file";
	}

	out.texture.assign(static_cast<size_t>(kTexW * kTexH), 0);
	std::string footer = text.substr(pct + 1);
	std::istringstream fl(footer);
	std::string line;
	int row = 0;
	while (row < kTexH && std::getline(fl, line)) {
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();
		}
		if (line.empty()) {
			continue;
		}
		const int n = static_cast<int>(std::min(line.size(), static_cast<size_t>(kTexW)));
		for (int x = 0; x < n; ++x) {
			const int v = fromHex(line[static_cast<size_t>(x)]);
			if (v >= 0) {
				out.texture[static_cast<size_t>(row * kTexW + x)] = static_cast<uint8_t>(v);
			}
		}
		++row;
	}

	r.ok = true;
	return r;
}

IoResult save(const std::string& path, const Model& model) {
	IoResult r;
	std::ofstream out(path, std::ios::binary | std::ios::trunc);
	if (!out) {
		r.error = "cannot write: " + path;
		return r;
	}

	out << "picocad;" << model.name << ';' << model.zoom << ';' << (model.background & 15) << ';'
		<< (model.alpha & 15) << '\n';
	out << "{\n";
	for (size_t mi = 0; mi < model.meshes.size(); ++mi) {
		const Mesh& m = model.meshes[mi];
		if (mi > 0) {
			out << ",{\n";
		} else {
			out << "{\n";
		}
		out << " name='" << m.name << "', pos={" << formatFloat(m.position.x) << ','
			<< formatFloat(m.position.y) << ',' << formatFloat(m.position.z) << "}, rot={"
			<< formatFloat(m.rotation.x) << ',' << formatFloat(m.rotation.y) << ','
			<< formatFloat(m.rotation.z) << "},\n";
		out << " v={\n";
		for (size_t vi = 0; vi < m.vertices.size(); ++vi) {
			const auto& v = m.vertices[vi];
			out << " {" << formatFloat(v.x) << ',' << formatFloat(v.y) << ',' << formatFloat(v.z)
				<< "}";
			if (vi + 1 < m.vertices.size()) {
				out << ",\n";
			} else {
				out << "\n";
			}
		}
		out << " },\n f={\n";
		for (size_t fi = 0; fi < m.faces.size(); ++fi) {
			const Face& f = m.faces[fi];
			out << " {";
			for (size_t ii = 0; ii < f.indices.size(); ++ii) {
				if (ii) {
					out << ',';
				}
				out << (f.indices[ii] + 1);
			}
			out << ", c=" << static_cast<int>(f.color & 15);
			if (f.dbl) {
				out << ", dbl=1";
			}
			if (f.notex) {
				out << ", notex=1";
			}
			if (!f.uvs.empty()) {
				out << ", uv={";
				for (size_t ui = 0; ui < f.uvs.size(); ++ui) {
					if (ui) {
						out << ',';
					}
					out << formatFloat(f.uvs[ui].x) << ',' << formatFloat(f.uvs[ui].y);
				}
				out << '}';
			}
			out << " }";
			if (fi + 1 < m.faces.size()) {
				out << ",\n";
			} else {
				out << "\n";
			}
		}
		out << " }\n}";
	}
	out << "\n}%\n";

	std::vector<uint8_t> tex = model.texture;
	tex.resize(static_cast<size_t>(kTexW * kTexH), 0);
	for (int y = 0; y < kTexH; ++y) {
		for (int x = 0; x < kTexW; ++x) {
			out << hexDigit(tex[static_cast<size_t>(y * kTexW + x)]);
		}
		out << '\n';
	}

	r.ok = out.good();
	if (!r.ok) {
		r.error = "write failed";
	}
	return r;
}

void toCMesh(const Mesh& in, rigkit::ecs::CMesh& out) {
	out = {};
	out.mode = rigkit::ecs::CMesh::Mode::Triangles;
	out.positions.reserve(in.vertices.size());
	for (const auto& v : in.vertices) {
		out.positions.push_back(in.position + v);
	}

	const bool anyUv = [&] {
		for (const auto& f : in.faces) {
			if (!f.notex && f.uvs.size() >= f.indices.size()) {
				return true;
			}
		}
		return false;
	}();
	if (anyUv) {
		out.texcoords.assign(out.positions.size(), glm::vec2{0.f, 0.f});
	}

	for (const Face& face : in.faces) {
		if (face.indices.size() < 3) {
			continue;
		}
		for (uint32_t vi : face.indices) {
			out.loops.push_back(vi < out.positions.size() ? vi : 0);
		}
		out.loopSizes.push_back(static_cast<uint32_t>(face.indices.size()));
		out.facePalette.push_back(face.color & 15);
		if (anyUv && !face.notex && face.uvs.size() == face.indices.size()) {
			for (size_t k = 0; k < face.indices.size(); ++k) {
				const uint32_t vi = face.indices[k];
				if (vi >= out.texcoords.size()) {
					continue;
				}
				glm::vec2 uv = face.uvs[k];
				uv.x = (uv.x * kUvUnit) / static_cast<float>(kTexW);
				uv.y = (uv.y * kUvUnit) / static_cast<float>(kTexH);
				out.texcoords[vi] = uv;
			}
		}
	}
	rigkit::ecs::meshTriangulate(out);
}

void fromCMesh(const rigkit::ecs::CMesh& mesh, const rigkit::ecs::CTransform& xf,
			   const std::string& name, int atlasW, int atlasH, Mesh& out) {
	out = {};
	out.name = name.empty() ? "mesh" : name;
	out.position = xf.position;
	out.rotation = {0.f, 0.f, 0.f};
	// Mesh verts are local; bake non-uniform scale into classic-txt verts (rotation stays on
	// present).
	out.vertices.clear();
	out.vertices.reserve(mesh.positions.size());
	for (const auto& p : mesh.positions) {
		out.vertices.push_back(p * xf.scale);
	}

	const int aw = atlasW > 0 ? atlasW : kTexW;
	const int ah = atlasH > 0 ? atlasH : kTexH;
	const bool hasUv = mesh.texcoords.size() == mesh.positions.size();

	auto emitFace = [&](uint32_t faceIndex) {
		uint32_t begin = 0, count = 0;
		if (!rigkit::ecs::meshFaceRange(mesh, faceIndex, begin, count)) {
			return;
		}
		Face f;
		f.indices.reserve(count);
		for (uint32_t c = 0; c < count; ++c) {
			f.indices.push_back(rigkit::ecs::meshFaceCorner(mesh, faceIndex, c));
		}
		if (faceIndex < mesh.facePalette.size()) {
			f.color = mesh.facePalette[faceIndex] & 15;
		}
		if (hasUv) {
			auto toPico = [&](uint32_t idx) {
				const glm::vec2 t = mesh.texcoords[idx];
				return glm::vec2(t.x * static_cast<float>(aw) / kUvUnit,
								 t.y * static_cast<float>(ah) / kUvUnit);
			};
			f.uvs.reserve(count);
			for (uint32_t vi : f.indices) {
				f.uvs.push_back(toPico(vi));
			}
		} else {
			f.notex = true;
		}
		out.faces.push_back(std::move(f));
	};

	const uint32_t nFaces = rigkit::ecs::meshFaceCount(mesh);
	for (uint32_t f = 0; f < nFaces; ++f) {
		emitFace(f);
	}
}

void applyTexture(const Model& model, rigkit::ecs::CIndexedAtlas& atlas) {
	const int w = model.texW > 0 ? model.texW : kTexW;
	const int h = model.texH > 0 ? model.texH : kTexH;
	// Never shrink an existing atlas (truck UVs assume 128x128); grow or stamp in-place.
	if (atlas.width < w || atlas.height < h || atlas.indices.empty()) {
		atlas.resize(std::max(atlas.width, w), std::max(atlas.height, h), 0);
	}
	const int copyW = std::min(w, atlas.width);
	const int copyH = std::min(h, atlas.height);
	for (int y = 0; y < copyH; ++y) {
		for (int x = 0; x < copyW; ++x) {
			const size_t src = static_cast<size_t>(y * w + x);
			const size_t dst = static_cast<size_t>(y * atlas.width + x);
			if (src < model.texture.size()) {
				atlas.indices[dst] = model.texture[src] & 15;
			}
		}
	}
}

std::vector<entt::entity> spawnModelEntities(rigkit::MEcs& ecs, const Model& model,
											 const rigkit::ecs::CDrawStyle& style) {
	std::vector<entt::entity> out;
	out.reserve(model.meshes.size());
	int i = 0;
	for (const Mesh& m : model.meshes) {
		rigkit::ecs::CMesh cm;
		toCMesh(m, cm);
		std::string name = m.name.empty() ? ("mesh-" + std::to_string(i)) : m.name;
		// Keep authored loops/UVs. makeMesh would weld first and orphan the indices.
		auto e = ecs.createEntity(name);
		ecs.addComponent<rigkit::ecs::CTransform>(e, {});
		ecs.addComponent<rigkit::ecs::CMesh>(e, std::move(cm));
		ecs.addComponent<rigkit::ecs::CDrawStyle>(e, style);
		out.push_back(e);
		++i;
	}
	return out;
}

} // namespace classic_txt
