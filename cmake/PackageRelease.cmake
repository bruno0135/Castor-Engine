# Monta la build de entrega con la estructura que pide la asignatura y la comprime:
#
#   dist/Castor Engine <version>/
#       CastorEngine/      -> CastorEngine.exe + DLLs necesarias + Assets/
#       README.md
#       LICENCE.md
#       Licences/
#   dist/CastorEngine-<version>.zip
#
# Se ejecuta con el target "package_release" (ver CMakeLists.txt); no hace falta llamarlo a mano.
# Variables de entrada: SOURCE_DIR, EXE_FILE, CONFIG, VERSION, OUTPUT_DIR

cmake_minimum_required(VERSION 3.21)
if(POLICY CMP0207)
    cmake_policy(SET CMP0207 NEW)   # rutas con / en GET_RUNTIME_DEPENDENCIES
endif()

foreach(var SOURCE_DIR EXE_FILE CONFIG VERSION OUTPUT_DIR)
    if(NOT DEFINED ${var} OR "${${var}}" STREQUAL "")
        message(FATAL_ERROR "PackageRelease: falta la variable ${var}")
    endif()
    file(TO_CMAKE_PATH "${${var}}" ${var})
endforeach()

# La entrega exige el ejecutable compilado en Release
if(NOT CONFIG STREQUAL "Release")
    message(FATAL_ERROR "La build de entrega tiene que ser Release (se ha compilado en '${CONFIG}'). "
                        "Usa: cmake --build --preset vs2022-package")
endif()

set(PACKAGE_NAME "Castor Engine ${VERSION}")
set(PACKAGE_ROOT "${OUTPUT_DIR}/${PACKAGE_NAME}")
set(ENGINE_DIR "${PACKAGE_ROOT}/CastorEngine")
set(ZIP_FILE "${OUTPUT_DIR}/CastorEngine-${VERSION}.zip")

# Empezar siempre desde cero: nada de restos de entregas anteriores
file(REMOVE_RECURSE "${PACKAGE_ROOT}")
file(REMOVE "${ZIP_FILE}")
file(MAKE_DIRECTORY "${ENGINE_DIR}")

# 1. Ejecutable
file(COPY "${EXE_FILE}" DESTINATION "${ENGINE_DIR}")

# 2. Solo las DLLs que el ejecutable necesita de verdad (se recorren sus dependencias),
#    no todo lo que haya en la carpeta de compilacion (restos antiguos, imgui.ini, etc.)
get_filename_component(EXE_DIR "${EXE_FILE}" DIRECTORY)
file(GET_RUNTIME_DEPENDENCIES
    EXECUTABLES "${EXE_FILE}"
    DIRECTORIES "${EXE_DIR}"
    RESOLVED_DEPENDENCIES_VAR allDlls
    UNRESOLVED_DEPENDENCIES_VAR unresolvedDlls
    PRE_EXCLUDE_REGEXES "^api-ms-" "^ext-ms-"
)
# Las DLLs del sistema (System32, runtime de MSVC instalado) no se copian: solo las que estan junto al .exe
file(REAL_PATH "${EXE_DIR}" exeDirReal)
string(TOLOWER "${exeDirReal}" exeDirLower)
set(resolvedDlls "")
foreach(dll IN LISTS allDlls)
    get_filename_component(dllDir "${dll}" DIRECTORY)
    file(REAL_PATH "${dllDir}" dllDirReal)
    string(TOLOWER "${dllDirReal}" dllDirLower)
    if(dllDirLower STREQUAL exeDirLower)
        list(APPEND resolvedDlls "${dll}")
        file(COPY "${dll}" DESTINATION "${ENGINE_DIR}")
    endif()
endforeach()
if(NOT resolvedDlls)
    message(FATAL_ERROR "No se ha encontrado ninguna DLL junto a ${EXE_FILE}")
endif()

# 3. Recursos: /Assets con sus .meta (la escena y los ficheros multimedia). /Library NO se entrega:
#    el motor la regenera al arrancar
file(COPY "${SOURCE_DIR}/Assets" DESTINATION "${ENGINE_DIR}")

# 4. Documentacion y licencias
file(COPY "${SOURCE_DIR}/README.md" "${SOURCE_DIR}/LICENCE.md" DESTINATION "${PACKAGE_ROOT}")
file(COPY "${SOURCE_DIR}/Licences" DESTINATION "${PACKAGE_ROOT}")

# Comprobaciones de la entrega
foreach(required "${ENGINE_DIR}/CastorEngine.exe" "${ENGINE_DIR}/Assets/StreetEnvironment/StreetEnvironment.fbx"
                 "${PACKAGE_ROOT}/README.md" "${PACKAGE_ROOT}/LICENCE.md" "${PACKAGE_ROOT}/Licences")
    if(NOT EXISTS "${required}")
        message(FATAL_ERROR "Falta en la build: ${required}")
    endif()
endforeach()
file(GLOB_RECURSE forbidden
    "${PACKAGE_ROOT}/*.pdb" "${PACKAGE_ROOT}/*.lib" "${PACKAGE_ROOT}/*.ilk" "${PACKAGE_ROOT}/*.exp"
    "${PACKAGE_ROOT}/*.ini" "${PACKAGE_ROOT}/*.flag" "${PACKAGE_ROOT}/*.log")
if(EXISTS "${ENGINE_DIR}/Library")
    list(APPEND forbidden "${ENGINE_DIR}/Library")
endif()
if(forbidden)
    message(FATAL_ERROR "La build contiene ficheros que no se deben entregar:\n${forbidden}")
endif()

# 5. Zip (con la carpeta "Castor Engine <version>" dentro)
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E tar cf "${ZIP_FILE}" --format=zip "${PACKAGE_NAME}"
    WORKING_DIRECTORY "${OUTPUT_DIR}"
    RESULT_VARIABLE zipResult
)
if(NOT zipResult EQUAL 0)
    message(FATAL_ERROR "No se ha podido crear ${ZIP_FILE}")
endif()

file(SIZE "${ZIP_FILE}" zipBytes)
math(EXPR zipMB "${zipBytes} / 1048576")
if(zipMB GREATER_EQUAL 200)
    message(FATAL_ERROR "El zip ocupa ${zipMB} MB (maximo 200 MB)")
endif()

list(LENGTH resolvedDlls dllCount)
message(STATUS "Build de entrega lista: ${ZIP_FILE} (${zipMB} MB, ${dllCount} DLLs)")
