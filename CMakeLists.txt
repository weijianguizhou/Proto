cmake_minimum_required(VERSION 3.20)

project(Proto VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "" FORCE)
endif()

option(PROTO_CONSOLE_ON_WINDOWS "Keep a console window attached to the GUI on Windows" OFF)
option(PROTO_DEPLOY_RUNTIME "Copy Qt/VTK runtime DLLs next to the executable on Windows" ON)

# Kept from the original CMake file: some VTK builds expect the MPI package to
# have been resolved by the consuming project.
find_package(MPI QUIET COMPONENTS C)

if(MSVC)
    # Sources and string literals are UTF-8; the Chinese UI needs /utf-8.
    add_compile_options(/utf-8 /permissive-)
endif()
if(WIN32)
    add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

# Qt5 (Debian's VTK Qt bindings) and Qt6 (Windows builds) are both supported.
find_package(Qt6 6.2 QUIET COMPONENTS Widgets OpenGL OpenGLWidgets)
if(Qt6_FOUND)
    set(PROTO_QT_MAJOR 6)
    set(PROTO_QT_LIBS Qt6::Widgets Qt6::OpenGL Qt6::OpenGLWidgets)
else()
    find_package(Qt5 5.15 REQUIRED COMPONENTS Widgets OpenGL)
    set(PROTO_QT_MAJOR 5)
    set(PROTO_QT_LIBS Qt5::Widgets Qt5::OpenGL)
endif()

find_package(VTK 9.1 REQUIRED COMPONENTS
    CommonCore
    CommonMath
    CommonDataModel
    CommonTransforms
    FiltersCore
    FiltersGeneral
    FiltersSources
    InteractionStyle
    RenderingCore
    RenderingOpenGL2
    RenderingAnnotation
    IOGeometry
    IOImage
    GUISupportQt
)

# Prefer a system tinyxml2 (Debian libtinyxml2-dev); otherwise use the bundled
# copy so Windows builds need no package manager step.
find_package(tinyxml2 CONFIG QUIET)
if(NOT tinyxml2_FOUND)
    add_library(proto_tinyxml2 STATIC third_party/tinyxml2/tinyxml2.cpp)
    target_include_directories(proto_tinyxml2 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/third_party/tinyxml2)
    add_library(tinyxml2::tinyxml2 ALIAS proto_tinyxml2)
endif()

set(PROTO_CORE_SOURCES
    src/core/Model.cpp
    src/core/Model.h
    src/core/Transform.h
    src/core/ViewPreset.h
    src/io/MeshLoader.cpp
    src/io/MeshLoader.h
    src/io/MjcfParser.cpp
    src/io/MjcfParser.h
    src/io/ParseResult.h
    src/io/PathResolver.cpp
    src/io/PathResolver.h
    src/io/PathUtils.cpp
    src/io/PathUtils.h
    src/io/UrdfParser.cpp
    src/io/UrdfParser.h
)

add_executable(proto
    src/main.cpp
    src/app/IconFactory.cpp
    src/app/IconFactory.h
    src/app/MainWindow.cpp
    src/app/MainWindow.h
    ${PROTO_CORE_SOURCES}
    src/render/SceneRenderer.cpp
    src/render/SceneRenderer.h
    resources/app.qrc
)

target_include_directories(proto PRIVATE src)
target_link_libraries(proto PRIVATE
    ${PROTO_QT_LIBS}
    tinyxml2::tinyxml2
    ${VTK_LIBRARIES}
)

vtk_module_autoinit(TARGETS proto MODULES ${VTK_LIBRARIES})

if(WIN32)
    enable_language(RC)
    target_sources(proto PRIVATE resources/windows/proto.rc)
    if(NOT PROTO_CONSOLE_ON_WINDOWS)
        set_target_properties(proto PROPERTIES WIN32_EXECUTABLE TRUE)
    endif()
endif()

# Headless parser/kinematics check (no Qt/VTK), useful in CI and on servers.
add_executable(proto_model_check
    tests/model_check.cpp
    src/core/Model.cpp
    src/core/Model.h
    src/core/Transform.h
    src/io/MjcfParser.cpp
    src/io/MjcfParser.h
    src/io/ParseResult.h
    src/io/PathResolver.cpp
    src/io/PathResolver.h
    src/io/PathUtils.cpp
    src/io/PathUtils.h
    src/io/UrdfParser.cpp
    src/io/UrdfParser.h
)
target_include_directories(proto_model_check PRIVATE src)
target_link_libraries(proto_model_check PRIVATE tinyxml2::tinyxml2)
if(WIN32)
    target_link_libraries(proto_model_check PRIVATE shell32)
endif()

# Locally built VTK (e.g. .deps/vtk-build) keeps its DLLs in bin/.
if(WIN32 AND PROTO_DEPLOY_RUNTIME)
    get_filename_component(PROTO_QT_BIN_DIR "${Qt${PROTO_QT_MAJOR}_DIR}/../../../bin" ABSOLUTE)
    find_program(PROTO_WINDEPLOYQT windeployqt HINTS "${PROTO_QT_BIN_DIR}" NO_DEFAULT_PATH)

    # VTK_DIR may be <build>/lib/cmake/vtk-<ver>, <build>, or an install prefix;
    # the DLLs always sit in a sibling bin/ of the tree that provides the config.
    set(PROTO_VTK_RUNTIME_DIRS "")
    foreach(_vtk_bin "${VTK_DIR}/bin" "${VTK_DIR}/../../../bin" "${VTK_DIR}/../../bin")
        get_filename_component(_vtk_bin "${_vtk_bin}" ABSOLUTE)
        if(EXISTS "${_vtk_bin}")
            list(APPEND PROTO_VTK_RUNTIME_DIRS "${_vtk_bin}")
        endif()
    endforeach()
    set(PROTO_VTK_RUNTIME_DLLS)
    foreach(_vtk_bin IN LISTS PROTO_VTK_RUNTIME_DIRS)
        file(GLOB _vtk_dlls "${_vtk_bin}/*.dll")
        list(APPEND PROTO_VTK_RUNTIME_DLLS ${_vtk_dlls})
    endforeach()

    set(PROTO_DEPLOY_COMMANDS)
    if(PROTO_VTK_RUNTIME_DLLS)
        list(APPEND PROTO_DEPLOY_COMMANDS COMMAND ${CMAKE_COMMAND} -E copy_if_different
             ${PROTO_VTK_RUNTIME_DLLS} $<TARGET_FILE_DIR:proto>)
    endif()
    if(PROTO_WINDEPLOYQT)
        list(APPEND PROTO_DEPLOY_COMMANDS COMMAND ${PROTO_WINDEPLOYQT} --no-translations
             --no-system-d3d-compiler --no-opengl-sw $<TARGET_FILE:proto>)
    endif()
    if(PROTO_DEPLOY_COMMANDS)
        add_custom_command(TARGET proto POST_BUILD ${PROTO_DEPLOY_COMMANDS}
            COMMENT "Deploying Qt/VTK runtime next to proto.exe")
    endif()
endif()

enable_testing()
add_test(NAME urdf_go2 COMMAND proto_model_check ${CMAKE_SOURCE_DIR}/examples/unitree_go2/go2.urdf)
add_test(NAME mjcf_go2 COMMAND proto_model_check ${CMAKE_SOURCE_DIR}/examples/unitree_go2/go2.xml)
add_test(NAME urdf_primitives COMMAND proto_model_check ${CMAKE_SOURCE_DIR}/examples/primitives.urdf)

include(GNUInstallDirs)
install(TARGETS proto RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES resources/icons/proto.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps RENAME proto.png)
