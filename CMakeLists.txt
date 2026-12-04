# The following lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.22)

file(TO_CMAKE_PATH "$ENV{IDF_PATH}" _idf_path_cmake)
include("${_idf_path_cmake}/tools/cmake/project.cmake")
# "Trim" the build. Include the minimal set of components, main, and anything it depends on.
idf_build_set_property(MINIMAL_BUILD ON)
project(bleprph)
