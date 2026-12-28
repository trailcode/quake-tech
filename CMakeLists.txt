# quake-tech: CMake + Dear ImGui + WebGPU + GLM (BSP / PVS world generation and rendering)
# Application target `quake-tech` lives in src/. Shared code lives in quake-tech-lib/.
# Tutorials under tuts/NN_name/ are self-contained snapshots, except modules a later
# lesson already introduced: those come from quake-tech-lib in namespace qt
# (`#include <geom/polygon.h>`, `#include <render/camera.h>`, `#include <ui/nav_cursor.h>`,
# and the other shared headers under quake-tech-lib/include).
# Native: NuGet GLFW + FetchContent WebGPU-distribution (wgpu-native or Dawn).
# Emscripten: emdawnwebgpu (requires emsdk >= 4.0.10).
cmake_minimum_required(VERSION 3.22.0 FATAL_ERROR)
project(quake-tech)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CMAKE_SOURCE_DIR}/cmake/")
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# Detect Emscripten early (toolchain sets EMSCRIPTEN=1; also match em++ paths).
if(EMSCRIPTEN OR CMAKE_CXX_COMPILER MATCHES "em\\+\\+")
  set(EMSCRIPTEN_BUILD TRUE)
  set(CMAKE_CXX_COMPILER_ID "Emscripten")
  message(STATUS "C++ compiler: Emscripten")
else()
  message(STATUS "C++ compiler: ${CMAKE_CXX_COMPILER_ID}")
endif()

# MSVC: drop leftover *_cpu projects from the earlier object-library layout.
if(MSVC AND NOT EMSCRIPTEN_BUILD)
  file(GLOB _pvs_old_cpu_proj
    "${CMAKE_BINARY_DIR}/*_cpu.vcxproj"
    "${CMAKE_BINARY_DIR}/*_cpu.vcxproj.filters"
    "${CMAKE_BINARY_DIR}/_cpu_scope/*/*.vcxproj"
    "${CMAKE_BINARY_DIR}/_cpu_scope/*/*.vcxproj.filters")
  if(_pvs_old_cpu_proj)
    file(REMOVE ${_pvs_old_cpu_proj})
  endif()
  if(EXISTS "${CMAKE_BINARY_DIR}/_cpu_scope")
    file(REMOVE_RECURSE "${CMAKE_BINARY_DIR}/_cpu_scope")
  endif()
  file(GLOB _pvs_old_cpu_dir LIST_DIRECTORIES true "${CMAKE_BINARY_DIR}/*_cpu.dir")
  foreach(_d ${_pvs_old_cpu_dir})
    if(IS_DIRECTORY "${_d}")
      file(REMOVE_RECURSE "${_d}")
    endif()
  endforeach()
endif()

set(BINARY_DIR ${${PROJECT_NAME}_BINARY_DIR})
set(GLFW_VERSION "3.3.0.1")

# Default native WebGPU backend: precompiled wgpu-native (fast). Use DAWN for richer diagnostics.
# Under emcmake, force EMDAWNWEBGPU (browser implementation + Dawn port).
if(EMSCRIPTEN OR EMSCRIPTEN_BUILD OR CMAKE_CXX_COMPILER_ID STREQUAL "Emscripten")
  set(WEBGPU_BACKEND "EMDAWNWEBGPU" CACHE STRING "WebGPU backend" FORCE)
else()
  set(WEBGPU_BACKEND "WGPU" CACHE STRING "WebGPU backend: WGPU or DAWN")
endif()
set(WEBGPU_BUILD_FROM_SOURCE OFF CACHE BOOL "Build Dawn from source instead of using precompiled binaries")

# Native Windows: NuGet GLFW when not using a toolchain file.
if(MSVC_VERSION AND NOT CMAKE_TOOLCHAIN_FILE AND NOT EMSCRIPTEN_BUILD)
  find_program(NUGET nuget)
  if(NOT NUGET)
    message(FATAL_ERROR "Cannot find nuget.\nInstall with e.g. choco install nuget.commandline")
  endif()
  execute_process(COMMAND ${NUGET} install glfw -Version ${GLFW_VERSION}
    -OutputDirectory "${CMAKE_BINARY_DIR}/thirdParty")
endif()

include(FetchContent)
FetchContent_Declare(
  webgpu
  GIT_REPOSITORY https://github.com/eliemichel/WebGPU-distribution
  GIT_TAG        v0.3.0-gamma
  GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(webgpu)

set(IMGUI_SRCS
  third_party/imgui/imgui.cpp
  third_party/imgui/imgui_draw.cpp
  third_party/imgui/imgui_tables.cpp
  third_party/imgui/imgui_widgets.cpp
  third_party/imgui/imgui_demo.cpp
  third_party/imgui/imgui_impl_glfw.cpp
  third_party/imgui/imgui_impl_wgpu.cpp
)

set(APP_INCLUDE_DIRS
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/third_party
  ${CMAKE_SOURCE_DIR}/third_party/imgui
  ${CMAKE_SOURCE_DIR}/third_party/glm
  ${CMAKE_SOURCE_DIR}/third_party/stb
)

# Defines every tutorial shares. Lesson-specific defines go through pvs_add_tutorial(... DEFS ...).
set(APP_COMPILE_DEFS
  GLM_ENABLE_EXPERIMENTAL
  GLM_FORCE_RADIANS
  NOMINMAX
  WIN32_LEAN_AND_MEAN
  _CRT_SECURE_NO_WARNINGS
  # Dev fallback so native finds DroidSans even when cwd is not the exe dir.
  "EMGUI_FONT_DIR=\"${CMAKE_SOURCE_DIR}/third_party/imgui/fonts\""
  # Dev fallback so native finds data/ (levels, textures) even when cwd is not the exe dir.
  "PVS_DATA_DIR=\"${CMAKE_SOURCE_DIR}/data\""
)

# Map WebGPU-distribution backend -> Dear ImGui wgpu backend define
if(EMSCRIPTEN_BUILD)
  # emdawnwebgpu (default under emcmake with WebGPU-distribution v0.3+)
  list(APPEND APP_COMPILE_DEFS IMGUI_IMPL_WEBGPU_BACKEND_DAWN)
elseif(WEBGPU_BACKEND STREQUAL "DAWN")
  list(APPEND APP_COMPILE_DEFS IMGUI_IMPL_WEBGPU_BACKEND_DAWN)
else()
  list(APPEND APP_COMPILE_DEFS IMGUI_IMPL_WEBGPU_BACKEND_WGPU)
endif()

source_group("imgui" FILES ${IMGUI_SRCS})

# ---------------------------------------------------------------------------
# quake-tech-lib: shared static library. Geom, sky, camera, and later modules a lesson no longer stores.
# Public headers live under quake-tech-lib/include (for example #include <ui/nav_cursor.h>).
# ---------------------------------------------------------------------------
add_library(quake-tech-lib STATIC
  quake-tech-lib/src/polygon.cpp
  quake-tech-lib/src/mesh.cpp
  quake-tech-lib/src/plane.cpp
  quake-tech-lib/src/sky.cpp
  quake-tech-lib/src/camera.cpp
  quake-tech-lib/src/nav_cursor.cpp
  quake-tech-lib/src/earth_nav.cpp
  quake-tech-lib/src/viewer_ui.cpp
  quake-tech-lib/src/viewer_world.cpp
  quake-tech-lib/src/viewer_portals_pvs.cpp
  quake-tech-lib/src/encode_rle.cpp
  quake-tech-lib/src/compile_node.cpp
  quake-tech-lib/src/pick.cpp
  quake-tech-lib/src/leaf_tree.cpp
  quake-tech-lib/src/query_leaf.cpp
  quake-tech-lib/src/query.cpp
  quake-tech-lib/src/bsp_layout_2d.cpp
  quake-tech-lib/src/bsp_tree.cpp
  quake-tech-lib/src/pvs_set.cpp
  quake-tech-lib/src/ops.cpp
  quake-tech-lib/src/world_test.cpp
  quake-tech-lib/src/frustum.cpp
  quake-tech-lib/src/world_io.cpp
  quake-tech-lib/src/csg_bool.cpp
  quake-tech-lib/src/clip2d.cpp
  quake-tech-lib/src/view_aux.cpp
  quake-tech-lib/src/wgpu_app.cpp
  quake-tech-lib/src/viewer_glue.cpp
  quake-tech-lib/src/view_collide.cpp
  quake-tech-lib/src/leaf_skeleton.cpp
  quake-tech-lib/include/geom/polygon.h
  quake-tech-lib/include/geom/mesh.h
  quake-tech-lib/include/geom/plane.h
  quake-tech-lib/include/geom/aabb.h
  quake-tech-lib/include/render/sky.h
  quake-tech-lib/include/render/camera.h
  quake-tech-lib/include/ui/nav_cursor.h
  quake-tech-lib/include/ui/earth_nav.h
  quake-tech-lib/include/ui/earth_nav.inl
  quake-tech-lib/include/ui/earth_pick.h
  quake-tech-lib/include/ui/viewer_ui.h
  quake-tech-lib/include/ui/viewer_ui.inl
  quake-tech-lib/include/ui/viewer_world.h
  quake-tech-lib/include/ui/viewer_portals_pvs.h
  quake-tech-lib/include/pvs/encode_rle.h
  quake-tech-lib/include/bsp/compile_node.h
  quake-tech-lib/include/bsp/pick.h
  quake-tech-lib/include/bsp/leaf_tree.h
  quake-tech-lib/include/bsp/query_leaf.h
  quake-tech-lib/include/bsp/query.h
  quake-tech-lib/include/ui/bsp_layout_2d.h
  quake-tech-lib/include/ui/bsp_tree.h
  quake-tech-lib/include/pvs/set.h
  quake-tech-lib/include/portal/portal.h
  quake-tech-lib/include/portal/ops.h
  quake-tech-lib/include/world/test.h
  quake-tech-lib/include/cull/frustum.h
  quake-tech-lib/include/world/io.h
  quake-tech-lib/include/csg/bool.h
  quake-tech-lib/include/csg/clip2d.h
  quake-tech-lib/include/view/view_aux.h
  quake-tech-lib/include/hal/wgpu_app.h
  quake-tech-lib/include/view/annotation_colors.h
  quake-tech-lib/include/view/viewer_glue.h
  quake-tech-lib/include/view/viewer_glue.inl
  quake-tech-lib/include/view/view_collide.h
  quake-tech-lib/include/view/view_collide.inl
  quake-tech-lib/include/view/leaf_skeleton.h
)
target_include_directories(quake-tech-lib PUBLIC
  ${CMAKE_SOURCE_DIR}/quake-tech-lib/include
  ${CMAKE_SOURCE_DIR}/third_party
  ${CMAKE_SOURCE_DIR}/third_party/imgui
)
target_link_libraries(quake-tech-lib PUBLIC webgpu)
target_compile_definitions(quake-tech-lib PUBLIC
  GLM_ENABLE_EXPERIMENTAL
  GLM_FORCE_RADIANS
  GLM_FORCE_DEPTH_ZERO_TO_ONE
)
set_target_properties(quake-tech-lib PROPERTIES FOLDER "libs")
if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Emscripten")
  target_link_libraries(quake-tech-lib PUBLIC quake-tech-imgui)
  target_compile_definitions(quake-tech-lib PUBLIC ${APP_COMPILE_DEFS})
endif()
if(MSVC)
  target_compile_options(quake-tech-lib PRIVATE /EHc /MP)
endif()

# Highlight overlay meshes (lesson 04 introduces a copy under tuts/04_*; lesson 06+ and the app use this lib).
add_library(quake-tech-overlay STATIC
  quake-tech-lib/src/overlay.cpp
  quake-tech-lib/include/render/overlay.h
  quake-tech-lib/include/render/overlay.inl
)
target_include_directories(quake-tech-overlay PUBLIC
  ${CMAKE_SOURCE_DIR}/quake-tech-lib/include
  ${CMAKE_SOURCE_DIR}/third_party
  ${CMAKE_SOURCE_DIR}/third_party/imgui
)
target_link_libraries(quake-tech-overlay PUBLIC quake-tech-lib)
target_compile_definitions(quake-tech-overlay PUBLIC
  GLM_ENABLE_EXPERIMENTAL
  GLM_FORCE_RADIANS
  GLM_FORCE_DEPTH_ZERO_TO_ONE
)
set_target_properties(quake-tech-overlay PROPERTIES FOLDER "libs")
if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Emscripten")
  target_compile_definitions(quake-tech-overlay PUBLIC ${APP_COMPILE_DEFS})
endif()
if(MSVC)
  target_compile_options(quake-tech-overlay PRIVATE /EHc /MP)
endif()
source_group("render" FILES
  quake-tech-lib/src/overlay.cpp
  quake-tech-lib/include/render/overlay.h
  quake-tech-lib/include/render/overlay.inl
)

source_group("hal" FILES
  quake-tech-lib/src/wgpu_app.cpp
  quake-tech-lib/include/hal/wgpu_app.h
)
source_group("view" FILES
  quake-tech-lib/src/viewer_glue.cpp
  quake-tech-lib/src/view_collide.cpp
  quake-tech-lib/src/leaf_skeleton.cpp
  quake-tech-lib/include/view/annotation_colors.h
  quake-tech-lib/include/view/viewer_glue.h
  quake-tech-lib/include/view/viewer_glue.inl
  quake-tech-lib/include/view/view_collide.h
  quake-tech-lib/include/view/view_collide.inl
  quake-tech-lib/include/view/leaf_skeleton.h
)
source_group("geom" FILES
  quake-tech-lib/src/polygon.cpp
  quake-tech-lib/src/mesh.cpp
  quake-tech-lib/src/plane.cpp
  quake-tech-lib/include/geom/polygon.h
  quake-tech-lib/include/geom/mesh.h
  quake-tech-lib/include/geom/plane.h
  quake-tech-lib/include/geom/aabb.h
)
source_group("render" FILES
  quake-tech-lib/src/sky.cpp
  quake-tech-lib/src/camera.cpp
  quake-tech-lib/include/render/sky.h
  quake-tech-lib/include/render/camera.h
)
source_group("ui" FILES
  quake-tech-lib/src/nav_cursor.cpp
  quake-tech-lib/src/earth_nav.cpp
  quake-tech-lib/src/viewer_ui.cpp
  quake-tech-lib/src/viewer_world.cpp
  quake-tech-lib/src/viewer_portals_pvs.cpp
  quake-tech-lib/src/bsp_layout_2d.cpp
  quake-tech-lib/src/bsp_tree.cpp
  quake-tech-lib/include/ui/nav_cursor.h
  quake-tech-lib/include/ui/earth_nav.h
  quake-tech-lib/include/ui/earth_nav.inl
  quake-tech-lib/include/ui/earth_pick.h
  quake-tech-lib/include/ui/viewer_ui.h
  quake-tech-lib/include/ui/viewer_ui.inl
  quake-tech-lib/include/ui/viewer_world.h
  quake-tech-lib/include/ui/viewer_portals_pvs.h
  quake-tech-lib/include/ui/bsp_layout_2d.h
  quake-tech-lib/include/ui/bsp_tree.h
)
source_group("pvs" FILES
  quake-tech-lib/src/encode_rle.cpp
  quake-tech-lib/src/pvs_set.cpp
  quake-tech-lib/include/pvs/encode_rle.h
  quake-tech-lib/include/pvs/set.h
)
source_group("bsp" FILES
  quake-tech-lib/src/compile_node.cpp
  quake-tech-lib/src/pick.cpp
  quake-tech-lib/src/leaf_tree.cpp
  quake-tech-lib/src/query_leaf.cpp
  quake-tech-lib/src/query.cpp
  quake-tech-lib/include/bsp/compile_node.h
  quake-tech-lib/include/bsp/pick.h
  quake-tech-lib/include/bsp/leaf_tree.h
  quake-tech-lib/include/bsp/query_leaf.h
  quake-tech-lib/include/bsp/query.h
)
source_group("portal" FILES
  quake-tech-lib/src/ops.cpp
  quake-tech-lib/include/portal/portal.h
  quake-tech-lib/include/portal/ops.h
)
source_group("world" FILES
  quake-tech-lib/src/world_test.cpp
  quake-tech-lib/src/world_io.cpp
  quake-tech-lib/include/world/test.h
  quake-tech-lib/include/world/io.h
)
source_group("cull" FILES
  quake-tech-lib/src/frustum.cpp
  quake-tech-lib/include/cull/frustum.h
)
source_group("csg" FILES
  quake-tech-lib/src/csg_bool.cpp
  quake-tech-lib/src/clip2d.cpp
  quake-tech-lib/include/csg/bool.h
  quake-tech-lib/include/csg/clip2d.h
)
source_group("view" FILES
  quake-tech-lib/src/view_aux.cpp
  quake-tech-lib/include/view/view_aux.h
)

# ---------------------------------------------------------------------------
# Platform setup
# ---------------------------------------------------------------------------
if(CMAKE_CXX_COMPILER_ID STREQUAL "Emscripten")
  # Emscripten (WebAssembly / WebGPU via emdawnwebgpu)
  if(EMSCRIPTEN_VERSION VERSION_LESS "4.0.10")
    message(FATAL_ERROR
      "quake-tech requires Emscripten >= 4.0.10 for emdawnwebgpu "
      "(found ${EMSCRIPTEN_VERSION}). Upgrade emsdk, e.g.:\n"
      "  cd C:\\src\\emsdk\n"
      "  .\\emsdk install latest\n"
      "  .\\emsdk activate latest\n"
      "  . .\\emsdk_env.ps1")
  endif()

  set(CMAKE_EXECUTABLE_SUFFIX ".html")
  # WebGPU port flags come from the `webgpu` target (EMDAWNWEBGPU). GLFW via contrib port.
  set(EMGUI_EMSCRIPTEN_GLFW3 "--use-port=contrib.glfw3" CACHE STRING "Emscripten GLFW port")

  set(_em_common_link
    "${EMGUI_EMSCRIPTEN_GLFW3}"
    "-sALLOW_MEMORY_GROWTH=1"
    "-sNO_EXIT_RUNTIME=0"
    # emdawn WaitAny (RequestAdapter/Device) needs async imports. Required for browser.
    # (JSPI is faster to link but still experimental / not everywhere.)
    "-sASYNCIFY=1"
    "-sEXPORTED_RUNTIME_METHODS=['UTF8ToString']"
    # "flag=value" (not "flag" "value") so CMake does not collapse repeated "--preload-file"
    # list entries into one flag. Add further data (levels, textures) the same way.
    "--preload-file=${CMAKE_SOURCE_DIR}/third_party/imgui/fonts/DroidSans.ttf@/DroidSans.ttf"
    "--shell-file" "${CMAKE_SOURCE_DIR}/web/shell.html"
  )

  if(CMAKE_BUILD_TYPE STREQUAL "Release")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fexceptions -O3")
    list(APPEND _em_common_link "-sASSERTIONS=0")
  else()
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fexceptions -gsource-map -O0")
    list(APPEND _em_common_link
      "-sASSERTIONS=1"
      "-gsource-map"
      "--source-map-base" "http://localhost:8000/")
  endif()

else()
  # Native (desktop)
  set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CMAKE_SOURCE_DIR}/cmake/modules")

  if(MSVC_VERSION AND NOT CMAKE_TOOLCHAIN_FILE)
    set(GLFW_ROOT_DIR ${BINARY_DIR}/thirdParty/glfw.${GLFW_VERSION}/build/native)
  endif()

  find_package(GLFW3 REQUIRED)

  # Shared dependency carrier: Dear ImGui sources plus GLFW, WebGPU, GLM include paths and defines.
  # Every tutorial executable and test executable links it.
  add_library(quake-tech-imgui STATIC ${IMGUI_SRCS})
  target_include_directories(quake-tech-imgui PUBLIC ${APP_INCLUDE_DIRS})
  target_compile_definitions(quake-tech-imgui PUBLIC ${APP_COMPILE_DEFS})
  target_link_libraries(quake-tech-imgui PUBLIC webgpu)
  set_target_properties(quake-tech-imgui PROPERTIES FOLDER "libs")

  if(GLFW3_INCLUDE_PATH)
    target_include_directories(quake-tech-imgui PUBLIC ${GLFW3_INCLUDE_PATH})
  endif()

  if(NOT MSVC)
    target_link_libraries(quake-tech-imgui PUBLIC -Wl,--no-as-needed ${GLFW3_LIBRARY} -Wl,--as-needed)
  else()
    target_link_libraries(quake-tech-imgui PUBLIC ${GLFW3_LIBRARY})
    target_compile_options(quake-tech-imgui PRIVATE /EHc /MP)
  endif()

  if(APPLE)
    target_link_libraries(quake-tech-imgui PUBLIC
      "-framework Cocoa" "-framework IOKit" "-framework CoreVideo" "-framework QuartzCore" "-framework Metal")
  endif()

  # Runtime files next to the executables (all tutorials share build/<config>/).
  if(MSVC_VERSION AND NOT CMAKE_TOOLCHAIN_FILE)
    set(_runtime_dlls
      ${BINARY_DIR}/thirdParty/glfw.${GLFW_VERSION}/build/native/bin/dynamic/v142/x64/glfw3.dll)
    set(_font_file ${CMAKE_SOURCE_DIR}/third_party/imgui/fonts/DroidSans.ttf)
    foreach(_dll ${_runtime_dlls})
      foreach(_cfg Release RelWithDebInfo MinSizeRel Debug)
        if(EXISTS "${_dll}")
          file(COPY "${_dll}" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/${_cfg}")
        endif()
      endforeach()
    endforeach()
    foreach(_cfg Release RelWithDebInfo MinSizeRel Debug)
      if(EXISTS "${_font_file}")
        file(COPY "${_font_file}" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/${_cfg}")
      endif()
    endforeach()
  endif()

  # Google Test (native only)
  FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        release-1.12.1
  )
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)

  enable_testing()
  include(GoogleTest)
endif()

# ---------------------------------------------------------------------------
# Tutorials
# ---------------------------------------------------------------------------
# pvs_add_tutorial(<dir under tuts/> <target> [DOC <lesson .md>] [DEFS <compile defs>...] [PRELOAD <src@dst>...])
#
# Layout of tuts/<dir>/:
#   tutNN.cpp, *.cpp, *.h  the lesson's code; tutNN.cpp is the entry point (tut01.cpp ... tut13.cpp)
#   geom/*.h, geom/*.cpp   present only when this lesson introduces or changes that geom module
#   render_sky.*, camera.* present only in the lesson that introduces them (lesson 02)
#   tests/*.cpp            Google Test sources (native only); built as <target>_tests when present.
#                          A later lesson keeps a test only when that file is new or changed.
#
# CPU sources (everything except tutNN.cpp and the viewer files renderer / view_aux / ui_* /
# render_sky) compile on the tutorial executable. Native tests link those .obj files so the
# sources compile once. Lessons 01-02 tests also link renderer.obj (and lesson 02 render_sky.obj)
# because smoke_test.cpp constructs a Renderer.
#
# A library module a lesson does not store locally comes from quake-tech-lib.

# MSVC: tests consume the executable's object files for the shared lesson sources.
function(pvs_msvc_link_exe_objects TEST_TARGET EXE_TARGET)
  if(NOT MSVC OR CMAKE_CXX_COMPILER_ID STREQUAL "Emscripten")
    return()
  endif()
  set(_objs)
  foreach(_src IN LISTS ARGN)
    if(_src)
      get_filename_component(_stem "${_src}" NAME_WE)
      list(APPEND _objs "${CMAKE_CURRENT_BINARY_DIR}/${EXE_TARGET}.dir/${CMAKE_CFG_INTDIR}/${_stem}.obj")
    endif()
  endforeach()
  if(NOT _objs)
    return()
  endif()
  # Link the objects directly so generate does not require the .obj files to exist yet.
  target_link_libraries(${TEST_TARGET} PRIVATE ${_objs})
  add_dependencies(${TEST_TARGET} ${EXE_TARGET})
endfunction()

function(pvs_add_tutorial TUT_DIR TUT_TARGET)
  cmake_parse_arguments(ARG "" "DOC" "DEFS;PRELOAD" ${ARGN})

  set(_dir "${CMAKE_SOURCE_DIR}/tuts/${TUT_DIR}")
  file(GLOB _srcs CONFIGURE_DEPENDS "${_dir}/*.cpp")
  file(GLOB _hdrs CONFIGURE_DEPENDS "${_dir}/*.h")
  file(GLOB _geom_srcs CONFIGURE_DEPENDS "${_dir}/geom/*.cpp")
  file(GLOB _geom_hdrs CONFIGURE_DEPENDS "${_dir}/geom/*.h")
  list(APPEND _srcs ${_geom_srcs})
  list(APPEND _hdrs ${_geom_hdrs})
  string(SUBSTRING "${TUT_DIR}" 0 2 _nn)
  set(_main_name "tut${_nn}.cpp")
  set(_main "${_dir}/${_main_name}")
  if(NOT EXISTS "${_main}")
    message(FATAL_ERROR "Tutorial ${TUT_DIR} is missing ${_main}")
  endif()
  # Drop the entry by filename so tests never compile a second main().
  set(_lesson_srcs)
  foreach(_src IN LISTS _srcs)
    get_filename_component(_name "${_src}" NAME)
    if(_name STREQUAL "${_main_name}")
      continue()
    endif()
    list(APPEND _lesson_srcs "${_src}")
  endforeach()
  set(_srcs ${_lesson_srcs})

  # Viewer-only translation units. Everything else in _srcs is CPU and shared with the tests.
  set(_view_srcs)
  set(_cpu_srcs)
  set(_renderer_src)
  set(_sky_src)
  foreach(_src IN LISTS _srcs)
    get_filename_component(_name "${_src}" NAME)
    if(_name STREQUAL "renderer.cpp")
      set(_renderer_src "${_src}")
      list(APPEND _view_srcs "${_src}")
    elseif(_name STREQUAL "render_sky.cpp")
      set(_sky_src "${_src}")
      list(APPEND _view_srcs "${_src}")
    elseif(_name STREQUAL "view_aux.cpp" OR _name STREQUAL "ui_bsp_tree.cpp" OR
           _name STREQUAL "ui_nav_cursor.cpp")
      list(APPEND _view_srcs "${_src}")
    else()
      list(APPEND _cpu_srcs "${_src}")
    endif()
  endforeach()

  if(CMAKE_CXX_COMPILER_ID STREQUAL "Emscripten")
    add_executable(${TUT_TARGET} ${_main} ${_view_srcs} ${_cpu_srcs} ${_hdrs} ${IMGUI_SRCS})
    target_include_directories(${TUT_TARGET} PRIVATE ${APP_INCLUDE_DIRS} ${_dir})
    target_compile_definitions(${TUT_TARGET} PRIVATE ${APP_COMPILE_DEFS} ${ARG_DEFS})
    target_compile_options(${TUT_TARGET} PRIVATE "${EMGUI_EMSCRIPTEN_GLFW3}")
    target_link_options(${TUT_TARGET} PRIVATE ${_em_common_link})
    if(ARG_PRELOAD)
      foreach(_preload IN LISTS ARG_PRELOAD)
        target_link_options(${TUT_TARGET} PRIVATE "--preload-file=${CMAKE_SOURCE_DIR}/${_preload}")
      endforeach()
    endif()
    target_link_libraries(${TUT_TARGET} PRIVATE webgpu)
    target_link_libraries(${TUT_TARGET} PRIVATE quake-tech-lib)
    if(NOT TUT_DIR STREQUAL "04_bsp_node_compiler")
      target_link_libraries(${TUT_TARGET} PRIVATE quake-tech-overlay)
    endif()
    target_copy_webgpu_binaries(${TUT_TARGET})
  else()
    add_executable(${TUT_TARGET} ${_main} ${_view_srcs} ${_cpu_srcs} ${_hdrs})
    target_include_directories(${TUT_TARGET} PRIVATE ${_dir})
    target_compile_definitions(${TUT_TARGET} PRIVATE ${ARG_DEFS})
    target_link_libraries(${TUT_TARGET} PRIVATE quake-tech-imgui quake-tech-lib)
    if(NOT TUT_DIR STREQUAL "04_bsp_node_compiler")
      target_link_libraries(${TUT_TARGET} PRIVATE quake-tech-overlay)
    endif()
    target_copy_webgpu_binaries(${TUT_TARGET})
    if(MSVC)
      target_compile_options(${TUT_TARGET} PRIVATE /EHc /MP)
      set_property(TARGET ${TUT_TARGET} PROPERTY
        VS_DEBUGGER_WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/${CMAKE_CFG_INTDIR})
    endif()

    # Stage DroidSans next to the executable.
    add_custom_command(
      TARGET ${TUT_TARGET} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/third_party/imgui/fonts/DroidSans.ttf
        $<TARGET_FILE_DIR:${TUT_TARGET}>/DroidSans.ttf
      COMMENT "Copying DroidSans.ttf for ${TUT_TARGET}")
    if(ARG_PRELOAD)
      foreach(_preload IN LISTS ARG_PRELOAD)
        string(REPLACE "@" ";" _preload_pair "${_preload}")
        list(GET _preload_pair 0 _preload_src)
        if(EXISTS "${CMAKE_SOURCE_DIR}/${_preload_src}")
          add_custom_command(
            TARGET ${TUT_TARGET} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
              "${CMAKE_SOURCE_DIR}/${_preload_src}"
              $<TARGET_FILE_DIR:${TUT_TARGET}>/
            COMMENT "Copying ${_preload_src} for ${TUT_TARGET}")
        endif()
      endforeach()
    endif()
  endif()
  set_target_properties(${TUT_TARGET} PROPERTIES FOLDER "tuts")

  # The lesson text rides along in the project so it is one click from the code.
  if(ARG_DOC)
    target_sources(${TUT_TARGET} PRIVATE ${ARG_DOC})
    set_source_files_properties(${ARG_DOC} PROPERTIES HEADER_FILE_ONLY TRUE)
  endif()

  # Visual Studio: lesson .h / .cpp live under a src filter next to tutNN.cpp.
  source_group("src" FILES ${_main} ${_view_srcs} ${_cpu_srcs} ${_hdrs})
  if(_geom_srcs OR _geom_hdrs)
    source_group("geom" FILES ${_geom_srcs} ${_geom_hdrs})
  endif()
  if(ARG_DOC)
    source_group("" FILES ${ARG_DOC})
  endif()

  # Unit tests (native only). MSVC links the tutorial executable's .obj files.
  # Other native generators compile the shared sources on the tests target.
  if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Emscripten")
    file(GLOB _tests CONFIGURE_DEPENDS "${_dir}/tests/*.cpp")
    if(_tests)
      set(_test_srcs ${_tests} ${_hdrs})
      set(_tests_need_renderer FALSE)
      foreach(_test IN LISTS _tests)
        file(STRINGS "${_test}" _renderer_incs REGEX "#include \"renderer\\.h\"")
        if(_renderer_incs)
          set(_tests_need_renderer TRUE)
        endif()
      endforeach()
      set(_test_shared_srcs ${_cpu_srcs})
      if(_tests_need_renderer AND _renderer_src)
        list(APPEND _test_shared_srcs "${_renderer_src}")
        if(_sky_src)
          list(APPEND _test_shared_srcs "${_sky_src}")
        endif()
      endif()
      if(NOT MSVC)
        list(APPEND _test_srcs ${_test_shared_srcs})
      endif()
      add_executable(${TUT_TARGET}_tests ${_test_srcs})
      target_include_directories(${TUT_TARGET}_tests PRIVATE ${_dir})
      target_compile_definitions(${TUT_TARGET}_tests PRIVATE ${ARG_DEFS} PVS_TUTORIAL_DIR="${_dir}")
      target_link_libraries(${TUT_TARGET}_tests PRIVATE GTest::gtest_main GTest::gmock_main quake-tech-imgui)
      if(MSVC)
        pvs_msvc_link_exe_objects(${TUT_TARGET}_tests ${TUT_TARGET} ${_test_shared_srcs})
      endif()
      target_link_libraries(${TUT_TARGET}_tests PRIVATE quake-tech-lib)
      if(NOT TUT_DIR STREQUAL "04_bsp_node_compiler")
        target_link_libraries(${TUT_TARGET}_tests PRIVATE quake-tech-overlay)
      endif()
      if(MSVC)
        target_compile_options(${TUT_TARGET}_tests PRIVATE /EHc /MP)
      endif()
      # Prefix keeps ctest names unique across tutorials (several tutorials share suite names).
      # Discovery runs the binary; cold start on Windows can exceed the default 5s.
      gtest_discover_tests(${TUT_TARGET}_tests TEST_PREFIX "${TUT_TARGET}." DISCOVERY_TIMEOUT 60)
      target_copy_webgpu_binaries(${TUT_TARGET}_tests)
      set_target_properties(${TUT_TARGET}_tests PROPERTIES FOLDER "tests")
      source_group("src" FILES ${_hdrs})
      if(_tests_need_renderer AND _renderer_src AND NOT MSVC)
        source_group("src" FILES "${_renderer_src}")
        if(_sky_src)
          source_group("src" FILES "${_sky_src}")
        endif()
      endif()
      source_group("tests" FILES ${_tests})
    endif()
  endif()
endfunction()

pvs_add_tutorial(01_scaffold          tut01_scaffold          DOC docs/tutorials/01-scaffold.md)
pvs_add_tutorial(02_camera_polygons   tut02_camera_polygons   DOC docs/tutorials/02-camera-polygons.md
                 DEFS GLM_FORCE_DEPTH_ZERO_TO_ONE)
pvs_add_tutorial(03_bsp_node_theory   tut03_bsp_node_theory   DOC docs/tutorials/03-bsp-node-theory.md
                 DEFS GLM_FORCE_DEPTH_ZERO_TO_ONE)
pvs_add_tutorial(04_bsp_node_compiler tut04_bsp_node_compiler DOC docs/tutorials/04-bsp-node-compiler.md
                 DEFS GLM_FORCE_DEPTH_ZERO_TO_ONE)
pvs_add_tutorial(05_player_collision  tut05_player_collision  DOC docs/tutorials/05-player-collision.md
                 DEFS GLM_FORCE_DEPTH_ZERO_TO_ONE)
pvs_add_tutorial(06_bsp_leaf_compiler tut06_bsp_leaf_compiler DOC docs/tutorials/06-bsp-leaf-compiler.md
                 DEFS GLM_FORCE_DEPTH_ZERO_TO_ONE)
pvs_add_tutorial(07_portal_generation tut07_portal_generation DOC docs/tutorials/07-portal-generation.md
                 DEFS GLM_FORCE_DEPTH_ZERO_TO_ONE)
pvs_add_tutorial(08_portal_clipping tut08_portal_clipping DOC docs/tutorials/08-portal-clipping.md
                 DEFS GLM_FORCE_DEPTH_ZERO_TO_ONE)
pvs_add_tutorial(09_pvs_theory tut09_pvs_theory DOC docs/tutorials/09-pvs-theory.md
                 DEFS GLM_FORCE_DEPTH_ZERO_TO_ONE)
pvs_add_tutorial(10_pvs_calculator tut10_pvs_calculator DOC docs/tutorials/10-pvs-calculator.md
                 DEFS GLM_FORCE_DEPTH_ZERO_TO_ONE)
pvs_add_tutorial(11_culling_io_validation tut11_culling_io_validation DOC docs/tutorials/11-culling-io-validation.md
                 DEFS GLM_FORCE_DEPTH_ZERO_TO_ONE
                 PRELOAD tuts/11_culling_io_validation/data/test_world.pvsb@/worlds/test_world.pvsb)
pvs_add_tutorial(12_csg_theory tut12_csg_theory DOC docs/tutorials/12-csg-theory.md
                 DEFS GLM_FORCE_DEPTH_ZERO_TO_ONE
                 PRELOAD tuts/12_csg_theory/data/test_world.pvsb@/worlds/test_world.pvsb)
pvs_add_tutorial(13_csg_brushes tut13_csg_brushes DOC docs/tutorials/13-csg-brushes.md
                 DEFS GLM_FORCE_DEPTH_ZERO_TO_ONE
                 PRELOAD tuts/13_csg_brushes/data/test_world.pvsb@/worlds/test_world.pvsb)

# ---------------------------------------------------------------------------
# Application (src/): generator + compile + PVS walk viewer. Shared modules come from quake-tech-lib.
# ---------------------------------------------------------------------------
file(GLOB _pvs_app_srcs CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/src/*.cpp")
file(GLOB _pvs_app_hdrs CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/src/*.h")
set(_pvs_app_main "${CMAKE_SOURCE_DIR}/src/main.cpp")
set(_pvs_app_renderer "${CMAKE_SOURCE_DIR}/src/renderer.cpp")
list(REMOVE_ITEM _pvs_app_srcs "${_pvs_app_main}")
set(_pvs_app_cpu_srcs ${_pvs_app_srcs})
list(REMOVE_ITEM _pvs_app_cpu_srcs "${_pvs_app_renderer}")

if(CMAKE_CXX_COMPILER_ID STREQUAL "Emscripten")
  add_executable(quake-tech ${_pvs_app_main} ${_pvs_app_renderer} ${_pvs_app_cpu_srcs} ${_pvs_app_hdrs} ${IMGUI_SRCS})
  target_include_directories(quake-tech PRIVATE ${APP_INCLUDE_DIRS} ${CMAKE_SOURCE_DIR}/src)
  target_compile_definitions(quake-tech PRIVATE ${APP_COMPILE_DEFS} GLM_FORCE_DEPTH_ZERO_TO_ONE)
  target_compile_options(quake-tech PRIVATE "${EMGUI_EMSCRIPTEN_GLFW3}")
  target_link_options(quake-tech PRIVATE ${_em_common_link})
  target_link_options(quake-tech PRIVATE "--preload-file=${CMAKE_SOURCE_DIR}/data/test_world.pvsb@/worlds/test_world.pvsb")
  target_link_libraries(quake-tech PRIVATE webgpu quake-tech-lib quake-tech-overlay)
  target_copy_webgpu_binaries(quake-tech)
else()
  add_executable(quake-tech ${_pvs_app_main} ${_pvs_app_renderer} ${_pvs_app_cpu_srcs} ${_pvs_app_hdrs})
  target_include_directories(quake-tech PRIVATE ${CMAKE_SOURCE_DIR}/src)
  target_compile_definitions(quake-tech PRIVATE GLM_FORCE_DEPTH_ZERO_TO_ONE)
  target_link_libraries(quake-tech PRIVATE quake-tech-imgui quake-tech-lib quake-tech-overlay)
  target_copy_webgpu_binaries(quake-tech)
  if(MSVC)
    target_compile_options(quake-tech PRIVATE /EHc /MP)
    set_property(TARGET quake-tech PROPERTY
      VS_DEBUGGER_WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/${CMAKE_CFG_INTDIR})
  endif()
  add_custom_command(
    TARGET quake-tech POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      ${CMAKE_SOURCE_DIR}/third_party/imgui/fonts/DroidSans.ttf
      $<TARGET_FILE_DIR:quake-tech>/DroidSans.ttf
    COMMENT "Copying DroidSans.ttf for quake-tech")
  if(EXISTS "${CMAKE_SOURCE_DIR}/data/test_world.pvsb")
    add_custom_command(
      TARGET quake-tech POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/data/test_world.pvsb"
        $<TARGET_FILE_DIR:quake-tech>/
      COMMENT "Copying data/test_world.pvsb for quake-tech")
  endif()

  file(GLOB _pvs_app_tests CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/tests/*.cpp")
  if(_pvs_app_tests)
    set(_pvs_app_test_srcs ${_pvs_app_tests} ${_pvs_app_hdrs})
    if(NOT MSVC)
      list(APPEND _pvs_app_test_srcs ${_pvs_app_renderer} ${_pvs_app_cpu_srcs})
    endif()
    add_executable(quake-tech_tests ${_pvs_app_test_srcs})
    target_include_directories(quake-tech_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_compile_definitions(quake-tech_tests PRIVATE GLM_FORCE_DEPTH_ZERO_TO_ONE)
    target_link_libraries(quake-tech_tests PRIVATE GTest::gtest_main GTest::gmock_main quake-tech-imgui
                          quake-tech-lib quake-tech-overlay)
    if(MSVC)
      pvs_msvc_link_exe_objects(quake-tech_tests quake-tech ${_pvs_app_cpu_srcs} ${_pvs_app_renderer})
      target_compile_options(quake-tech_tests PRIVATE /EHc /MP)
    endif()
    gtest_discover_tests(quake-tech_tests TEST_PREFIX "quake-tech." DISCOVERY_TIMEOUT 60)
    target_copy_webgpu_binaries(quake-tech_tests)
    set_target_properties(quake-tech_tests PROPERTIES FOLDER "tests")
    source_group("src" FILES ${_pvs_app_hdrs})
    if(NOT MSVC)
      source_group("src" FILES ${_pvs_app_renderer})
    endif()
    source_group("tests" FILES ${_pvs_app_tests})
  endif()
endif()
set_target_properties(quake-tech PROPERTIES FOLDER "app")
if(MSVC)
  set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT quake-tech)
endif()
source_group("src" FILES ${_pvs_app_main} ${_pvs_app_renderer} ${_pvs_app_cpu_srcs} ${_pvs_app_hdrs})

# ---------------------------------------------------------------------------
# IDE project for non-compiled files: agents/, docs/ (except lesson .md), src/doc/, scripts/, root markers
# ---------------------------------------------------------------------------
set(_pvs_doc_files)

# Each entry: <folder under repo root> <IDE group prefix>. Nested folders mirror in Solution Explorer.
foreach(_pair "agents|agents" "docs|docs" "src/doc|src\\doc" "scripts|scripts")
  string(REPLACE "|" ";" _pair_list "${_pair}")
  list(GET _pair_list 0 _dir)
  list(GET _pair_list 1 _prefix)
  file(GLOB_RECURSE _files CONFIGURE_DEPENDS LIST_DIRECTORIES false "${CMAKE_SOURCE_DIR}/${_dir}/*")
  if(_files AND _dir STREQUAL "docs")
    # Lesson markdown rides on each tutorial target at the project root. TREE here would also nest it there.
    list(FILTER _files EXCLUDE REGEX "[/\\\\]docs[/\\\\]tutorials[/\\\\]")
  endif()
  if(_files)
    source_group(TREE "${CMAKE_SOURCE_DIR}/${_dir}" PREFIX "${_prefix}" FILES ${_files})
    foreach(_f ${_files})
      file(RELATIVE_PATH _f_rel "${CMAKE_SOURCE_DIR}" "${_f}")
      list(APPEND _pvs_doc_files "${_f_rel}")
    endforeach()
  endif()
endforeach()


# Root markers 
foreach(_doc README.md agents.md .gitignore .gitattributes .clang-format third_party/imgui/PATCHES.md)
  if(EXISTS ${CMAKE_SOURCE_DIR}/${_doc})
    source_group("" FILES ${CMAKE_SOURCE_DIR}/${_doc})
    list(APPEND _pvs_doc_files "${_doc}")
  endif()
endforeach()

add_custom_target(quake-tech_docs SOURCES ${_pvs_doc_files})
set_target_properties(quake-tech_docs PROPERTIES FOLDER "docs")
