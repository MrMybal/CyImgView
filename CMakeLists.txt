cmake_minimum_required(VERSION 3.20)
project(CyImgView LANGUAGES C CXX)
# Detect the target before enabling the Windows-only resource compiler.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    enable_testing()
    add_subdirectory(linux)
    return()
endif()
enable_language(RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# CRT statique : un seul .exe, aucun redistribuable à installer
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

add_compile_definitions(UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00)
set(CYIMG_WARNINGS /utf-8 /W4 /permissive- /Zc:__cplusplus /EHsc)

set(OUT_DIR ${CMAKE_BINARY_DIR}/bin)
option(CYIMG_DEVELOPMENT_BUILD "Disable updates in an unmanaged development build" ON)


# --- Code partagé (application, plugins) -----------------------------------------
# deflate/zlib, archives zip, décodage des formats GPU par blocs (BC1 à BC7)
add_library(cyimg_support STATIC src/inflate.cpp src/zip.cpp src/gpu_decode.cpp src/i18n.cpp)
target_compile_options(cyimg_support PRIVATE ${CYIMG_WARNINGS})
target_include_directories(cyimg_support PUBLIC src include)
target_link_libraries(cyimg_support PUBLIC d3d11 advapi32 shell32)

add_library(cyimg_metadata STATIC src/metadata.cpp src/metadata_dialog.cpp)
target_compile_options(cyimg_metadata PRIVATE ${CYIMG_WARNINGS})
target_include_directories(cyimg_metadata PUBLIC src include)
target_link_libraries(cyimg_metadata PUBLIC cyimg_support windowscodecs propsys ole32 bcrypt
    comctl32 comdlg32 dwmapi uxtheme)

add_library(cyimg_update STATIC src/updater.cpp)
target_compile_options(cyimg_update PRIVATE ${CYIMG_WARNINGS})
target_include_directories(cyimg_update PUBLIC src)
target_include_directories(cyimg_update SYSTEM PRIVATE third_party/cyinstaller-client third_party/nlohmann)
target_link_libraries(cyimg_update PUBLIC shell32)

# --- Langues ---------------------------------------------------------------------------------
# Tous les fichiers src/lang/*.lang sont intégrés comme ressources « LANG » (voir src/i18n.h) :
# gen/lang.rc est régénéré à chaque configuration, et les .rc sont recompilés quand un .lang change.
file(GLOB CYIMG_LANG_FILES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/lang/*.lang)
set(CYIMG_LANG_RC "")
set(lang_id 1)
foreach(f ${CYIMG_LANG_FILES})
    file(TO_NATIVE_PATH "${f}" native)
    string(REPLACE "\\" "\\\\" native "${native}")
    string(APPEND CYIMG_LANG_RC "${lang_id} LANG \"${native}\"
")
    math(EXPR lang_id "${lang_id} + 1")
endforeach()
file(WRITE ${CMAKE_BINARY_DIR}/gen/lang.rc.tmp "${CYIMG_LANG_RC}")
file(COPY_FILE ${CMAKE_BINARY_DIR}/gen/lang.rc.tmp ${CMAKE_BINARY_DIR}/gen/lang.rc ONLY_IF_DIFFERENT)
set_source_files_properties(src/app.rc tools/bench.rc PROPERTIES
    OBJECT_DEPENDS "${CYIMG_LANG_FILES};${CMAKE_BINARY_DIR}/gen/lang.rc")
set_property(SOURCE src/app.rc APPEND PROPERTY OBJECT_DEPENDS
    "${CMAKE_SOURCE_DIR}/src/app.ico;${CMAKE_SOURCE_DIR}/src/cyimg-document.ico;${CMAKE_SOURCE_DIR}/src/resource.h")

# --- Application -----------------------------------------------------------------------------
add_executable(CyImgView WIN32
    src/main.cpp
    src/viewer.cpp
    src/help.cpp
    src/viewer_help.cpp
    src/decoder.cpp
    src/loader.cpp
    src/folder.cpp
    src/save.cpp
    src/viewer_edit.cpp
    src/viewer_layers.cpp
    src/new_document_dialog.cpp
    src/viewer_document.cpp
    src/viewer_metadata.cpp
    src/viewer_project.cpp
    src/viewer_effects.cpp
    src/viewer_modes.cpp
    src/viewer_develop.cpp
    src/develop_effect.cpp
    src/viewer_update.cpp
    src/viewer_settings.cpp
    src/viewer_extra.cpp
    src/viewer_slideshow.cpp
    src/viewer_openwith.cpp
    src/viewer_editplugins.cpp
    src/edit_plugins.cpp
    src/app.rc
    src/app.manifest)
target_compile_options(CyImgView PRIVATE ${CYIMG_WARNINGS})
target_link_libraries(CyImgView PRIVATE cyimg_support d2d1 d3d11 dxgi dwrite windowscodecs shlwapi dwmapi shell32
    ole32 propsys comctl32 comdlg32 bcrypt dxguid version uxtheme cyimg_metadata cyimg_update)
target_compile_definitions(CyImgView PRIVATE CYIMG_DEVELOPMENT_BUILD=$<BOOL:${CYIMG_DEVELOPMENT_BUILD}>)
target_include_directories(CyImgView PRIVATE ${CMAKE_BINARY_DIR}/gen)
set_target_properties(CyImgView PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${OUT_DIR})

# Local documentation is part of every application build. Reading needs no Node runtime.
find_program(CYIMG_NODE NAMES node node.exe REQUIRED)
add_custom_target(cyimg_help ALL
    COMMAND "${CYIMG_NODE}" "${CMAKE_SOURCE_DIR}/.CyDocBuild/build.mjs" --out "${OUT_DIR}/Documentation"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    COMMENT "Generate offline CyDoc manual")
add_dependencies(CyImgView cyimg_help)

option(CYIMG_EDITOR_TESTS "Build offscreen editor integration tests" OFF)
option(CYIMG_UPDATER_TESTS "Build CyInstaller adapter and next-version integration tests" OFF)
option(CYIMG_METADATA_TESTS "Build metadata read/write and plugin integration tests" OFF)
if(CYIMG_METADATA_TESTS)
    add_executable(cyimg_metadata_tests tools/metadata_tests.cpp tools/metadata_ui_tests.cpp src/save.cpp src/help.cpp src/app.rc)
    target_include_directories(cyimg_metadata_tests PRIVATE ${CMAKE_BINARY_DIR}/gen)
    target_compile_options(cyimg_metadata_tests PRIVATE ${CYIMG_WARNINGS})
    target_link_libraries(cyimg_metadata_tests PRIVATE cyimg_metadata shlwapi)
    set_target_properties(cyimg_metadata_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${OUT_DIR})
    add_library(metadata_example SHARED tools/metadata_test_plugin.cpp)
    target_include_directories(metadata_example PRIVATE include)
    target_compile_options(metadata_example PRIVATE ${CYIMG_WARNINGS})
    set_target_properties(metadata_example PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${OUT_DIR}/testplugins)
    add_dependencies(cyimg_metadata_tests metadata_example)
endif()
if(CYIMG_EDITOR_TESTS)
    get_target_property(editor_sources CyImgView SOURCES)
    list(REMOVE_ITEM editor_sources src/main.cpp)
    add_executable(cyimg_editor_tests tools/editor_tests.cpp ${editor_sources})
    add_dependencies(cyimg_editor_tests cyimg_help)
    target_compile_options(cyimg_editor_tests PRIVATE ${CYIMG_WARNINGS})
    target_compile_definitions(cyimg_editor_tests PRIVATE CYIMG_DEVELOPMENT_BUILD=1)
    target_include_directories(cyimg_editor_tests PRIVATE ${CMAKE_BINARY_DIR}/gen)
    get_target_property(editor_libraries CyImgView LINK_LIBRARIES)
    target_link_libraries(cyimg_editor_tests PRIVATE ${editor_libraries})
    set_target_properties(cyimg_editor_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${OUT_DIR})
endif()

if(CYIMG_UPDATER_TESTS)
    add_executable(cyimg_updater_tests tools/updater_tests.cpp src/app.rc)
    target_compile_options(cyimg_updater_tests PRIVATE ${CYIMG_WARNINGS})
    target_include_directories(cyimg_updater_tests PRIVATE ${CMAKE_BINARY_DIR}/gen)
    target_include_directories(cyimg_updater_tests SYSTEM PRIVATE third_party/nlohmann)
    target_link_libraries(cyimg_updater_tests PRIVATE cyimg_update)
    set_target_properties(cyimg_updater_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${OUT_DIR})
    add_executable(cyimg_update_mock tools/updater_test_engine.cpp)
    target_compile_options(cyimg_update_mock PRIVATE ${CYIMG_WARNINGS})
    set_target_properties(cyimg_update_mock PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${OUT_DIR}/testplugins)
    add_dependencies(cyimg_updater_tests cyimg_update_mock)
    get_target_property(update_test_sources CyImgView SOURCES)
    add_executable(CyImgViewUpdateNext WIN32 ${update_test_sources})
    target_compile_options(CyImgViewUpdateNext PRIVATE ${CYIMG_WARNINGS})
    file(READ "${CMAKE_SOURCE_DIR}/src/version.h" update_version_header)
    string(REGEX MATCH "CYIMG_VERSION_PATCH ([0-9]+)" update_version_match "${update_version_header}")
    math(EXPR update_next_patch "${CMAKE_MATCH_1}+1")
    target_compile_definitions(CyImgViewUpdateNext PRIVATE CYIMG_DEVELOPMENT_BUILD=0 CYIMG_UPDATE_TEST_BUILD=1 CYIMG_INTEGRATION_TEST_PATCH=${update_next_patch})
    target_include_directories(CyImgViewUpdateNext PRIVATE ${CMAKE_BINARY_DIR}/gen)
    get_target_property(update_test_libraries CyImgView LINK_LIBRARIES)
    target_link_libraries(CyImgViewUpdateNext PRIVATE ${update_test_libraries})
    add_dependencies(CyImgViewUpdateNext cyimg_help)
    set_target_properties(CyImgViewUpdateNext PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/integration-next OUTPUT_NAME CyImgView)
endif()

# Banc d'essai console du décodage et de l'adaptateur CyInstaller.
add_executable(cyimg_bench tools/bench.cpp tools/bench.rc src/decoder.cpp src/folder.cpp src/save.cpp)
target_compile_options(cyimg_bench PRIVATE ${CYIMG_WARNINGS})
target_link_libraries(cyimg_bench PRIVATE cyimg_support windowscodecs shlwapi ole32 propsys cyimg_update)
target_include_directories(cyimg_bench PRIVATE ${CMAKE_BINARY_DIR}/gen)
set_target_properties(cyimg_bench PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${OUT_DIR})

# --- Plugins ---------------------------------------------------------------------------------
# cyimg_add_plugin(nom sources...) : DLL dans bin/plugins, liée au code partagé.
function(cyimg_add_plugin name)
    # Informations de version (éditeur, description) intégrées à chaque DLL
    set(CYIMG_RC_NAME ${name})
    configure_file(${CMAKE_SOURCE_DIR}/src/plugin_version.rc.in ${CMAKE_BINARY_DIR}/gen/plugin_${name}.rc @ONLY)
    add_library(${name} SHARED ${ARGN} ${CMAKE_BINARY_DIR}/gen/plugin_${name}.rc)
    target_compile_options(${name} PRIVATE "$<$<COMPILE_LANGUAGE:C,CXX>:/utf-8;/W4;/EHsc>")
    target_link_libraries(${name} PRIVATE cyimg_support)
    set_target_properties(${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${OUT_DIR}/plugins)
endfunction()

# Plugins de test (volontairement défaillants) : jamais livrés, compilés dans bin/testplugins.
# -DCYIMG_TEST_PLUGINS=ON pour les construire (tests de robustesse de l'hôte).
option(CYIMG_TEST_PLUGINS "Compiler les plugins de test (bin/testplugins, non livrés)" OFF)

# Chaque dossier plugins/<nom>/ décrit sa compilation dans un plugin.cmake.
# -DCYIMG_ONLY_PLUGINS="a;b" : ne configure que ces plugins (développement, builds parallèles).
set(CYIMG_ONLY_PLUGINS "" CACHE STRING "Liste de plugins à configurer (vide = tous)")
file(GLOB CYIMG_PLUGIN_SCRIPTS CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/plugins/*/plugin.cmake)
foreach(script ${CYIMG_PLUGIN_SCRIPTS})
    get_filename_component(CYIMG_PLUGIN_DIR ${script} DIRECTORY)
    get_filename_component(CYIMG_PLUGIN_NAME ${CYIMG_PLUGIN_DIR} NAME)
    if(CYIMG_ONLY_PLUGINS AND NOT CYIMG_PLUGIN_NAME IN_LIST CYIMG_ONLY_PLUGINS)
        continue()
    endif()
    include(${script})
endforeach()
