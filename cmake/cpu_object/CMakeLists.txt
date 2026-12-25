# Object library for CPU sources. This directory scope keeps HEADER_FILE_ONLY on the
# viewer/tests listing of the same paths from turning the real compile into a no-op.
# Parent sets PVS_CPU_* before add_subdirectory.

add_library(${PVS_CPU_TARGET} OBJECT ${PVS_CPU_SRCS} ${PVS_CPU_HDRS})
target_include_directories(${PVS_CPU_TARGET} PRIVATE ${PVS_CPU_INCLUDES})
target_compile_definitions(${PVS_CPU_TARGET} PRIVATE ${PVS_CPU_DEFS})
if(PVS_CPU_LIB)
  target_link_libraries(${PVS_CPU_TARGET} PUBLIC ${PVS_CPU_LIB})
endif()
if(CMAKE_CXX_COMPILER_ID STREQUAL "Emscripten")
  target_compile_options(${PVS_CPU_TARGET} PRIVATE "${EMGUI_EMSCRIPTEN_GLFW3}")
elseif(MSVC)
  target_compile_options(${PVS_CPU_TARGET} PRIVATE /EHc /MP)
endif()
set_target_properties(${PVS_CPU_TARGET} PROPERTIES FOLDER "${PVS_CPU_FOLDER}")
source_group("src" FILES ${PVS_CPU_SRCS} ${PVS_CPU_HDRS})
if(PVS_CPU_GEOM)
  source_group("geom" FILES ${PVS_CPU_GEOM})
endif()
