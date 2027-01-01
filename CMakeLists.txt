cmake_minimum_required(VERSION 3.16)

# For a CMake project that does not use libnima. In your CMakeLists.txt:
#
#   add_subdirectory(osal)
#   add_subdirectory(dtmf)
#   target_link_libraries(${CMAKE_PROJECT_NAME} nimaltd::dtmf)
#
# INTERFACE on purpose, the same kind of target libnima writes: the sources are
# compiled as part of your own target, so they find main.h and the HAL with your
# include paths and defines. The host tests are a project of their own, in test/.

add_library(dtmf_lib INTERFACE)
add_library(nimaltd::dtmf ALIAS dtmf_lib)

target_sources(dtmf_lib INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/dtmf.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/dtmf_send.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/dtmf_receive.c)
target_include_directories(dtmf_lib INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(dtmf_lib INTERFACE c_std_11)

# dtmf waits through osal. Add it to the build as well, with
# add_subdirectory(osal), before or after this one.
target_link_libraries(dtmf_lib INTERFACE nimaltd::osal)
