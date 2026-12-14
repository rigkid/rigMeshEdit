file(READ "${CMAKE_CURRENT_LIST_DIR}/pack.json" PACK_JSON)
string(JSON PACK_NAME GET "${PACK_JSON}" name)

foreach(_dep IN ITEMS rigComponent rigSystems rig3D rigObj rigProject)
	if(NOT TARGET ${_dep})
		if(DEFINED RIGKIT_ROOT AND NOT RIGKIT_ROOT STREQUAL "")
			set(_dep_dir "${RIGKIT_ROOT}/packs/${_dep}")
		else()
			set(_dep_dir "${CMAKE_SOURCE_DIR}/packs/${_dep}")
		endif()
		if(EXISTS "${_dep_dir}/CMakeLists.txt")
			add_subdirectory("${_dep_dir}" "${CMAKE_BINARY_DIR}/packs/${_dep}")
		else()
			message(FATAL_ERROR "rigMeshEdit requires ${_dep} under packs/${_dep}")
		endif()
	endif()
endforeach()

# Soft-pull rigImGui when present for gizmo + editor windows; topology & picking are UI-free.
if(NOT TARGET rigImGui)
	if(DEFINED RIGKIT_ROOT AND NOT RIGKIT_ROOT STREQUAL "")
		set(_rigImGui_dir "${RIGKIT_ROOT}/packs/rigImGui")
	else()
		set(_rigImGui_dir "${CMAKE_SOURCE_DIR}/packs/rigImGui")
	endif()
	if(EXISTS "${_rigImGui_dir}/CMakeLists.txt")
		add_subdirectory("${_rigImGui_dir}" "${CMAKE_BINARY_DIR}/packs/rigImGui")
	endif()
endif()

set(_meshedit_src
	src/rigMeshEdit.cpp
	src/rigMeshEdit.h
	src/MeshEditSerializers.cpp
	src/MeshEditSerializers.h
	src/MeshPick.cpp
	src/MeshPick.h
	src/MeshTopo.cpp
	src/MeshTopo.h
)

set(_imguizmo_dir "${CMAKE_CURRENT_LIST_DIR}/../rigImGui/third_party/ImGuizmo")
set(_filebrowser_dir "${CMAKE_CURRENT_LIST_DIR}/../rigImGui/third_party/imgui-filebrowser")
set(_meshedit_has_imgui FALSE)
if(TARGET rigImGui AND EXISTS "${_imguizmo_dir}/ImGuizmo.cpp")
	set(_meshedit_has_imgui TRUE)
	list(APPEND _meshedit_src
		src/MeshGizmo.cpp
		src/MeshGizmo.h
		src/MeshEditWindow.cpp
		src/MeshEditWindow.h
		src/TexturePaintWindow.cpp
		src/TexturePaintWindow.h
	)
	# Prefer ImGuizmo already compiled into rigImGui (Gizmo3D); only compile a
	# private copy when the host built rigImGui without 3D / ImGuizmo.
	get_target_property(_rigimgui_has_imguizmo rigImGui RIGIMGUI_HAS_IMGUIZMO)
	if(NOT _rigimgui_has_imguizmo)
		list(APPEND _meshedit_src ${_imguizmo_dir}/ImGuizmo.cpp)
	endif()
endif()

add_library(${PACK_NAME} STATIC ${_meshedit_src})
target_link_libraries(${PACK_NAME} PUBLIC rigkit rigComponent rigSystems rig3D rigObj rigProject)
target_include_directories(${PACK_NAME} PUBLIC
	$<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/src>
)
if(_meshedit_has_imgui)
	target_link_libraries(${PACK_NAME} PUBLIC rigImGui)
	target_include_directories(${PACK_NAME} PUBLIC
		$<BUILD_INTERFACE:${_imguizmo_dir}>
	)
	target_include_directories(${PACK_NAME} PRIVATE
		${_filebrowser_dir}
	)
endif()
message(STATUS "Configured pack: ${PACK_NAME} (mesh edit; imgui=${_meshedit_has_imgui})")
