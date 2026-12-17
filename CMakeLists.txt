cmake_minimum_required(VERSION 3.21)

# Las dependencias las instala vcpkg en modo manifiesto (vcpkg.json).
# El toolchain de vcpkg lo pasa CMakePresets.json a partir de la variable de entorno VCPKG_ROOT.
project(CastorEngine LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SDL3 CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)
find_package(OpenGL REQUIRED)
find_package(assimp CONFIG REQUIRED)
find_package(DevIL REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

file(GLOB_RECURSE ENGINE_SOURCES 
    "src/*.cpp"
    "src/*.h"
)

add_executable(CastorEngine 
    main.cpp
    ${ENGINE_SOURCES}
)

# Show src/ folder structure in Visual Studio Solution Explorer
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}/src" PREFIX "Source Files\\Engine" FILES ${ENGINE_SOURCES})

target_include_directories(CastorEngine PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Los fuentes estan en UTF-8 sin BOM: sin /utf-8, MSVC los lee en la pagina de codigos
# del sistema y los textos con tildes de la interfaz salen mal
if(MSVC)
    target_compile_options(CastorEngine PRIVATE /utf-8)
endif()

target_link_libraries(CastorEngine PRIVATE
    SDL3::SDL3
    glad::glad
    glm::glm
    imgui::imgui
    OpenGL::GL
    assimp::assimp
    DevIL::IL
    DevIL::ILU
    nlohmann_json::nlohmann_json
)

if(TARGET DevIL::ILUT)
    target_link_libraries(CastorEngine PRIVATE DevIL::ILUT)
endif()

# Build de entrega: "cmake --build --preset vs2022-package" compila en Release y genera
# dist/CastorEngine-<version>.zip con la estructura de carpetas de la entrega (ver cmake/PackageRelease.cmake)
set(CASTOR_VERSION "v2.0" CACHE STRING "Version de la build de entrega (nombre de la carpeta y del zip)")
add_custom_target(package_release
    COMMAND ${CMAKE_COMMAND}
        -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}
        -DEXE_FILE=$<TARGET_FILE:CastorEngine>
        -DCONFIG=$<CONFIG>
        -DVERSION=${CASTOR_VERSION}
        -DOUTPUT_DIR=${CMAKE_CURRENT_SOURCE_DIR}/dist
        -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/PackageRelease.cmake
    DEPENDS CastorEngine
    COMMENT "Generando la build de entrega ${CASTOR_VERSION}"
    VERBATIM
)

set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT CastorEngine)
# Al depurar desde Visual Studio, ejecutar desde la raiz del repositorio (donde esta Assets/)
set_property(TARGET CastorEngine PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
