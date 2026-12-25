cmake_minimum_required(VERSION 3.21)

project(TemplateBuild VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.6 REQUIRED COMPONENTS
    Gui
    Qml
    Quick
    QuickControls2
    QuickDialogs2
)

qt_standard_project_setup()

qt_add_executable(TemplateBuild
    WIN32
    MACOSX_BUNDLE
    resources.qrc
    src/archive.cpp
    src/archive.h
    src/controller.cpp
    src/controller.h
    src/golden.cpp
    src/golden.h
    src/json.cpp
    src/json.h
    src/main.cpp
    src/tweaklistmodel.cpp
    src/tweaklistmodel.h
    src/validation.cpp
    src/validation.h
    third_party/miniz/miniz.c
    third_party/miniz/miniz_tdef.c
    third_party/miniz/miniz_tinfl.c
    third_party/miniz/miniz_zip.c
)

target_include_directories(TemplateBuild PRIVATE
    src
    third_party/miniz
)

target_link_libraries(TemplateBuild PRIVATE
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::QuickDialogs2
)

set_target_properties(TemplateBuild PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_BUNDLE_NAME "TemplateBuild"
    MACOSX_BUNDLE_GUI_IDENTIFIER "com.goldenshq.templatebuild"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
)

install(TARGETS TemplateBuild
    BUNDLE DESTINATION .
    RUNTIME DESTINATION bin
)
