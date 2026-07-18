cmake_minimum_required(VERSION 3.20)

project(
    vortex_telemetry
    VERSION 0.1.0
    DESCRIPTION "Binary UDP telemetry library for Vortex robotics systems"
    LANGUAGES CXX
)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

find_package(Boost REQUIRED)
find_package(Threads REQUIRED)

add_library(vortex_telemetry
    src/telemetry_protocol.cpp
    src/telemetry_publisher.cpp
    src/telemetry_receiver.cpp
)

add_library(
    vortex::telemetry
    ALIAS
    vortex_telemetry
)

set_target_properties(
    vortex_telemetry
    PROPERTIES
        EXPORT_NAME telemetry
        VERSION ${PROJECT_VERSION}
        SOVERSION ${PROJECT_VERSION_MAJOR}
)

target_compile_features(
    vortex_telemetry
    PUBLIC
        cxx_std_20
)

target_include_directories(
    vortex_telemetry
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_link_libraries(
    vortex_telemetry
    PUBLIC
        Boost::headers
        Threads::Threads
)

target_compile_options(
    vortex_telemetry
    PRIVATE
        $<$<CXX_COMPILER_ID:GNU,Clang>:
            -Wall
            -Wextra
            -Wpedantic
        >
)


set(
    vortex_telemetry_cmake_install_dir
    "${CMAKE_INSTALL_LIBDIR}/cmake/vortex_telemetry"
)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/vortex_telemetryConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/vortex_telemetryConfig.cmake"
    INSTALL_DESTINATION
        "${vortex_telemetry_cmake_install_dir}"
)

write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/vortex_telemetryConfigVersion.cmake"
    VERSION
        ${PROJECT_VERSION}
    COMPATIBILITY
        SameMajorVersion
)

install(
    TARGETS
        vortex_telemetry
    EXPORT
        vortex_telemetry_targets
    ARCHIVE DESTINATION
        ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION
        ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION
        ${CMAKE_INSTALL_BINDIR}
    INCLUDES DESTINATION
        ${CMAKE_INSTALL_INCLUDEDIR}
)

install(
    DIRECTORY
        "${CMAKE_CURRENT_SOURCE_DIR}/include/"
    DESTINATION
        ${CMAKE_INSTALL_INCLUDEDIR}
)

install(
    EXPORT
        vortex_telemetry_targets
    FILE
        vortex_telemetryTargets.cmake
    NAMESPACE
        vortex::
    DESTINATION
        "${vortex_telemetry_cmake_install_dir}"
)

install(
    FILES
        "${CMAKE_CURRENT_BINARY_DIR}/vortex_telemetryConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/vortex_telemetryConfigVersion.cmake"
    DESTINATION
        "${vortex_telemetry_cmake_install_dir}"
)

