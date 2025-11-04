cmake_minimum_required(VERSION 3.15)
project(hello_cpp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(hello
    src/main.cpp
)

# 先尝试用 CMake 包配置查找 Arrow
find_package(Arrow QUIET)          # 不强制指定组件，先尝试一次

# Helper: 尝试链接一组可能存在的 Arrow 目标名
function(link_arrow_targets target)
  foreach(t ${ARGN})
    if(TARGET ${t})
      message(STATUS "Linking target ${t} for ${target}")
      target_link_libraries(${target} PRIVATE ${t})
    endif()
  endforeach()
endfunction()

if(Arrow_FOUND)
  message(STATUS "Arrow package found via find_package (Arrow_FOUND=TRUE)")

  # 尝试多种可能的 target 名称
  link_arrow_targets(hello
    Arrow::arrow
    Arrow::arrow_shared
    Arrow::arrow_static
    Arrow::arrow_bundled_dependencies
    Arrow::io
    Arrow::ipc
    Arrow::arrow_io
    Arrow::arrow_ipc
    Arrow::arrow_io_shared
    Arrow::arrow_ipc_shared
  )

  # 如果没有任何 target 被链接，仍然可以继续到手动查找步骤下方
endif()

# 如果 find_package 没有提供可用的目标，转为手动查找 include/lib（支持 conda env）
if(NOT TARGET Arrow::arrow AND NOT TARGET Arrow::arrow_shared AND NOT TARGET Arrow::arrow_static)
  message(STATUS "Arrow CMake targets not found via find_package, trying manual locate")

  set(_search_prefixes)
  if(DEFINED ENV{CONDA_PREFIX})
    list(APPEND _search_prefixes $ENV{CONDA_PREFIX})
  endif()
  if(DEFINED CMAKE_PREFIX_PATH)
    list(APPEND _search_prefixes ${CMAKE_PREFIX_PATH})
  endif()
  list(APPEND _search_prefixes /usr /usr/local /opt)

  find_path(ARROW_INCLUDE_DIR NAMES arrow/api.h PATHS ${_search_prefixes} PATH_SUFFIXES include include/arrow Library/include)
  find_library(ARROW_LIB NAMES arrow libarrow PATHS ${_search_prefixes} PATH_SUFFIXES lib lib64 Library/lib)
  find_library(ARROW_IPC_LIB NAMES arrow_ipc libarrow_ipc arrow_ipc_shared PATHS ${_search_prefixes} PATH_SUFFIXES lib lib64 Library/lib)

  if(ARROW_INCLUDE_DIR AND ARROW_LIB)
    message(STATUS "Found Arrow include: ${ARROW_INCLUDE_DIR}")
    message(STATUS "Found Arrow libraries: ${ARROW_LIB} ${ARROW_IPC_LIB}")
    target_include_directories(hello PRIVATE ${ARROW_INCLUDE_DIR})
    if(ARROW_IPC_LIB)
      target_link_libraries(hello PRIVATE ${ARROW_LIB} ${ARROW_IPC_LIB})
    else()
      target_link_libraries(hello PRIVATE ${ARROW_LIB})
    endif()
  else()
    message(FATAL_ERROR "Arrow not found. Install arrow-cpp into your conda env or set Arrow_DIR to the Arrow CMake config directory.")
  endif()
endif()

# 查找并链接 JsonCpp（增强查找与回退）
# 先尝试 CMake package config（conda/multi-platform 安装会提供）
find_package(JsonCpp CONFIG QUIET)
if(TARGET JsonCpp::JsonCpp)
  message(STATUS "Linking JsonCpp::JsonCpp")
  target_link_libraries(hello PRIVATE JsonCpp::JsonCpp)
else()
  # 回退：常见库名与头文件位置
  if(NOT DEFINED _search_prefixes)
    set(_search_prefixes)
    if(DEFINED ENV{CONDA_PREFIX})
      list(APPEND _search_prefixes $ENV{CONDA_PREFIX})
    endif()
    list(APPEND _search_prefixes /usr /usr/local /opt)
  endif()

  find_path(JSONCPP_INCLUDE_DIR NAMES json/json.h PATHS ${_search_prefixes} PATH_SUFFIXES include include/jsoncpp Library/include)
  find_library(JSONCPP_LIBRARY NAMES jsoncpp libjsoncpp jsoncpp_lib PATHS ${_search_prefixes} PATH_SUFFIXES lib lib64 Library/lib)

  if(JSONCPP_INCLUDE_DIR AND JSONCPP_LIBRARY)
    message(STATUS "Found JsonCpp include: ${JSONCPP_INCLUDE_DIR}")
    message(STATUS "Found JsonCpp library: ${JSONCPP_LIBRARY}")
    target_include_directories(hello PRIVATE ${JSONCPP_INCLUDE_DIR})
    target_link_libraries(hello PRIVATE ${JSONCPP_LIBRARY})
  else()
    message(WARNING "JsonCpp not found. The json example may fail to link if JsonCpp is missing.")
  endif()
endif()

set_target_properties(hello PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)