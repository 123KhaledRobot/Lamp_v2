# The following lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.22)

# Include the Bluetooth-optimized mbedTLS preset configuration
# This provides optimized settings for Bluetooth applications
# You can customize these settings using 'idf.py menuconfig' or additional config files
file(TO_CMAKE_PATH "$ENV{IDF_PATH}" _idf_path_cmake)
list(APPEND sdkconfig_defaults "${_idf_path_cmake}/components/mbedtls/config/mbedtls_preset_bt.conf")
include("${_idf_path_cmake}/tools/cmake/project.cmake")
# "Trim" the build. Include the minimal set of components, main, and anything it depends on.
idf_build_set_property(MINIMAL_BUILD ON)
project(bleprph)
