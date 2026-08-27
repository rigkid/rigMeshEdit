# lowpoly - Low Poly Editor

![preview](img/preview.png)

Low-poly mesh editor on **rigMeshEdit**: 16-color palette, banded + ordered dither shade, full-res 3D bed, Mesh Edit with face/point gizmo, UV sheet / indexed texture paint, optional node-driven orbit. Product chrome is Blender-inspired - reusable data stays in packs.

Thin gizmo smoke stays in [`../gizmo`](../gizmo) (pack README screenshot). This app is the fuller editor demo.

Imports and exports the classic `.txt` project format used by [picoCAD](https://johanpeitz.itch.io/picocad) (Johan Peitz - trademark his; this demo is an independent, unaffiliated importer). Wire magic stays `picocad;...` for file compatibility.

Depends on **rigComponent** + **rigSystems** + **rigProject** + **rigRender3D** + **rigObj** + **rigImGui** + **rigMeshEdit** + **rigNodeComponent** + **rigNodeEditor**.

- Product scene (truck + palette + atlas); edit UI from **rigMeshEdit**
- Editor chrome: Dark theme, status bar, **Tool Shelf** (Object/Face + Select/Move/Rotate/Scale)
- Full-res 3D bed (`CCamera` present 0 = viewport); classic `.txt` atlas stays 128-wide
- Tool Shelf **Add**: Cube / Plane / Triangle / Pyramid / Octahedron (`CMesh`)
- Object gizmo sits on the mesh bounds; Face / Vertex + **Move/Rotate/Scale** drags those points
- Dock layout: Tool Shelf + **Outliner** left, empty center = **3D GL bed**, Properties/Mesh Edit/Texture Paint right, Node Editor / Classic .txt / Log bottom
- **Tab** = Object to Vertex to Face · **Space** = auto-orbit (off by default) · **V/W/E/R** = tools
- **MMB** orbit · **Shift+MMB** pan · **Wheel** zoom
- Face mode Tool Shelf: Extrude / Inset / Subdivide / Delete (also Texture Paint)
- Node delete removes graph nodes; unlinked refs stop writing (delete LFO to no more Speed drive)
- Scene save/load via **rigProject** (`.rig`) - Mesh Edit: Open/Save Scene
- Classic `.txt` interchange - panel **Classic .txt** (Open / Save / Load `data/demo.txt`)
- Node Editor: **Ref** sinks drive `camera` OrbitDrive + `key-light` color
- Extrude / inset (welded) / delete + compact verts (Texture Paint)

```bash
cmake -S packs/rigMeshEdit/examples/lowpoly -B packs/rigMeshEdit/examples/lowpoly/build
cmake --build packs/rigMeshEdit/examples/lowpoly/build --target lowpoly
./packs/rigMeshEdit/examples/lowpoly/build/bin/lowpoly/lowpoly
```

If a previous session already wrote `imgui.ini`, reset docks via View > Workspace or delete `data/user/workspaces/imgui.ini` once to pick up the new first-run layout.
