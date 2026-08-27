# rigMeshEdit


![preview](examples/gizmo/img/preview.png)


Transform edit via [ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo); OBJ via **rigObj**; scene `.rig` via **rigProject**. Texture Paint edits atlas / faces; `MeshTopo` extrude/inset/delete/subdivide mutates n-gon `CMesh` faces (quads stay quads).

## API

```cpp
#include "MeshTopo.h"
rig::meshEdit::extrudeFaces(mesh, faces, 0.25f);         // welded region
rig::meshEdit::extrudeFacesSeparate(mesh, faces, 0.25f); // per-face islands
rig::meshEdit::insetFaces(mesh, faces, 0.25f);           // welded inset
rig::meshEdit::deleteFaces(mesh, faces);                 // + compact verts
rig::meshEdit::subdivideFaces(mesh, faces);              // mid-edge 1 to 4
rig::meshEdit::compactVertices(mesh);
// Face verts: drawSelected() uses CFaceSelection when non-empty
```

Pack `setup()` registers **Mesh Edit** + **Texture Paint** when rigImGui is attached. Register **rigProject** in the app for scene Open/Save.

## Hero

[examples/gizmo](examples/gizmo/)

```bash
cmake -S examples/gizmo -B examples/gizmo/build
cmake --build examples/gizmo/build --target gizmo
```

Fuller low-poly editor (palette mesh, Tool Shelf, classic `.txt`, nodes):

```bash
cmake -S examples/lowpoly -B examples/lowpoly/build
cmake --build examples/lowpoly/build --target lowpoly
```

[API/docs](https://rigkid.github.io/rigMeshEdit/)
