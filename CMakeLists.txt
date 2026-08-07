file(READ "${CMAKE_CURRENT_LIST_DIR}/pack.json" PACK_JSON)
string(JSON PACK_NAME GET "${PACK_JSON}" name)

if(NOT TARGET rigComponent)
	if(DEFINED RIGKIT_ROOT AND NOT RIGKIT_ROOT STREQUAL "")
		set(_rigComponent_dir "${RIGKIT_ROOT}/packs/rigComponent")
	else()
		set(_rigComponent_dir "${CMAKE_SOURCE_DIR}/packs/rigComponent")
	endif()
	if(EXISTS "${_rigComponent_dir}/CMakeLists.txt")
		add_subdirectory("${_rigComponent_dir}" "${CMAKE_BINARY_DIR}/packs/rigComponent")
	else()
		message(FATAL_ERROR "rigMeshEdit requires rigComponent under packs/rigComponent")
	endif()
endif()

if(NOT TARGET rigSystems)
	if(DEFINED RIGKIT_ROOT AND NOT RIGKIT_ROOT STREQUAL "")
		set(_rigSystems_dir "${RIGKIT_ROOT}/packs/rigSystems")
	else()
		set(_rigSystems_dir "${CMAKE_SOURCE_DIR}/packs/rigSystems")
	endif()
	if(EXISTS "${_rigSystems_dir}/CMakeLists.txt")
		add_subdirectory("${_rigSystems_dir}" "${CMAKE_BINARY_DIR}/packs/rigSystems")
	else()
		message(FATAL_ERROR "rigMeshEdit requires rigSystems under packs/rigSystems")
	endif()
endif()

if(NOT TARGET rigImGui)
	if(DEFINED RIGKIT_ROOT AND NOT RIGKIT_ROOT STREQUAL "")
		set(_rigImGui_dir "${RIGKIT_ROOT}/packs/rigImGui")
	else()
		set(_rigImGui_dir "${CMAKE_SOURCE_DIR}/packs/rigImGui")
	endif()
	if(EXISTS "${_rigImGui_dir}/CMakeLists.txt")
		add_subdirectory("${_rigImGui_dir}" "${CMAKE_BINARY_DIR}/packs/rigImGui")
	else()
		message(FATAL_ERROR "rigMeshEdit requires rigImGui under packs/rigImGui")
	endif()
endif()

if(NOT TARGET rigObj)
	if(DEFINED RIGKIT_ROOT AND NOT RIGKIT_ROOT STREQUAL "")
		set(_rigObj_dir "${RIGKIT_ROOT}/packs/rigObj")
	else()
		set(_rigObj_dir "${CMAKE_SOURCE_DIR}/packs/rigObj")
	endif()
	if(EXISTS "${_rigObj_dir}/CMakeLists.txt")
		add_subdirectory("${_rigObj_dir}" "${CMAKE_BINARY_DIR}/packs/rigObj")
	else()
		message(FATAL_ERROR "rigMeshEdit requires rigObj under packs/rigObj")
	endif()
endif()

if(NOT TARGET rigProject)
	if(DEFINED RIGKIT_ROOT AND NOT RIGKIT_ROOT STREQUAL "")
		set(_rigProject_dir "${RIGKIT_ROOT}/packs/rigProject")
	else()
		set(_rigProject_dir "${CMAKE_SOURCE_DIR}/packs/rigProject")
	endif()
	if(EXISTS "${_rigProject_dir}/CMakeLists.txt")
		add_subdirectory("${_rigProject_dir}" "${CMAKE_BINARY_DIR}/packs/rigProject")
	else()
		message(FATAL_ERROR "rigMeshEdit requires rigProject under packs/rigProject")
	endif()
endif()

set(_imguizmo_dir "${CMAKE_CURRENT_LIST_DIR}/../rigImGui/third_party/ImGuizmo")
set(_filebrowser_dir "${CMAKE_CURRENT_LIST_DIR}/../rigImGui/third_party/imgui-filebrowser")
if(NOT EXISTS "${_imguizmo_dir}/ImGuizmo.cpp")
	message(FATAL_ERROR "ImGuizmo not found at ${_imguizmo_dir}")
endif()

add_library(${PACK_NAME} STATIC
	src/rigMeshEdit.cpp
	src/rigMeshEdit.h
	src/MeshGizmo.cpp
	src/MeshGizmo.h
	src/MeshPick.cpp
	src/MeshPick.h
	src/MeshTopo.cpp
	src/MeshTopo.h
	src/MeshEditWindow.cpp
	src/MeshEditWindow.h
	src/TexturePaintWindow.cpp
	src/TexturePaintWindow.h
	${_imguizmo_dir}/ImGuizmo.cpp
)
target_link_libraries(${PACK_NAME} PUBLIC rigkit rigComponent rigSystems rigImGui rigObj rigProject)
target_include_directories(${PACK_NAME} PUBLIC
	$<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/src>
	$<BUILD_INTERFACE:${_imguizmo_dir}>
)
target_include_directories(${PACK_NAME} PRIVATE
	${_filebrowser_dir}
)
message(STATUS "Configured pack: ${PACK_NAME} (ImGuizmo mesh edit)")
