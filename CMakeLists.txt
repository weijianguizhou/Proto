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

find_package(MPI QUIET COMPONENTS C)

# Debian's libvtk9-qt-dev is built against Qt5, so v0.1 targets Qt5.
# The application code avoids Qt5-only APIs and can migrate to Qt6 once VTK
# is rebuilt with Qt6 support.
find_package(Qt5 5.15 REQUIRED COMPONENTS Widgets OpenGL)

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

find_package(tinyxml2 CONFIG REQUIRED)

add_executable(proto
    src/main.cpp
    src/app/IconFactory.cpp
    src/app/IconFactory.h
    src/app/MainWindow.cpp
    src/app/MainWindow.h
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
    src/io/UrdfParser.cpp
    src/io/UrdfParser.h
    src/render/SceneRenderer.cpp
    src/render/SceneRenderer.h
    resources/app.qrc
)

target_include_directories(proto PRIVATE src)
target_link_libraries(proto PRIVATE
    Qt5::Widgets
    Qt5::OpenGL
    tinyxml2::tinyxml2
    ${VTK_LIBRARIES}
)

vtk_module_autoinit(TARGETS proto MODULES ${VTK_LIBRARIES})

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
    src/io/UrdfParser.cpp
    src/io/UrdfParser.h
)
target_include_directories(proto_model_check PRIVATE src)
target_link_libraries(proto_model_check PRIVATE tinyxml2::tinyxml2)

enable_testing()
add_test(NAME urdf_go2 COMMAND proto_model_check ${CMAKE_SOURCE_DIR}/examples/unitree_go2/go2.urdf)
add_test(NAME mjcf_go2 COMMAND proto_model_check ${CMAKE_SOURCE_DIR}/examples/unitree_go2/go2.xml)
add_test(NAME urdf_primitives COMMAND proto_model_check ${CMAKE_SOURCE_DIR}/examples/primitives.urdf)

include(GNUInstallDirs)
install(TARGETS proto RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES resources/icons/proto.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps RENAME proto.png)
