cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(emu-loader-esp32)

# FabGL includes Arduino and HTTP client headers without declaring those dependencies
idf_component_get_property(fabgl_lib fabgl COMPONENT_LIB)
foreach(dep arduino esp_http_client)
  idf_component_get_property(dep_lib ${dep} COMPONENT_LIB)
  target_link_libraries(${fabgl_lib} PUBLIC ${dep_lib})
endforeach()
target_include_directories(${fabgl_lib} PUBLIC ${CMAKE_SOURCE_DIR}/compat)

# FabGL needs the core of Arduino but none of its libraries, and the loader does not need the network
# part of FabGL: neither compiles without IPv6
function(leave_out component regex)
  idf_component_get_property(lib ${component} COMPONENT_LIB)
  get_target_property(sources ${lib} SOURCES)
  list(FILTER sources EXCLUDE REGEX "${regex}")
  set_target_properties(${lib} PROPERTIES SOURCES "${sources}")
endfunction()
leave_out(arduino "(^|/)libraries/")
leave_out(fabgl "/network/")
