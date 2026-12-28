cmake_minimum_required(VERSION 3.16)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(libdfmt VERSION 3.1.0 LANGUAGES CXX)
endif()

add_library(dfmt
  src/art.cpp
  src/cprintf.cpp
  src/dfmt.cpp
  src/logging.cpp)
add_library(dfmt::dfmt ALIAS dfmt)

target_include_directories(dfmt PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>)
set_target_properties(dfmt PROPERTIES
  CXX_STANDARD 17
  CXX_STANDARD_REQUIRED ON
  CXX_EXTENSIONS OFF
  CXX_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON)
target_compile_definitions(dfmt PRIVATE DFMT_BUILDING_LIBRARY)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(dfmt PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  include(GNUInstallDirs)
  install(TARGETS dfmt
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
  install(FILES
    include/dfmt.h
    include/dfmt.hpp
    include/dfmt_export.h
    include/cprintf.h
    include/art.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
endif()
