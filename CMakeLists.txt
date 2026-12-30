cmake_minimum_required(VERSION 3.21)
project(AILauncher VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
if(APPLE AND NOT TARGET WrapOpenGL::WrapOpenGL)
    # Older Qt kits can request the removed AGL framework on recent macOS SDKs.
    find_package(OpenGL REQUIRED)
    add_library(WrapOpenGL::WrapOpenGL INTERFACE IMPORTED)
    target_link_libraries(WrapOpenGL::WrapOpenGL INTERFACE OpenGL::GL)
endif()
find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Network Svg Concurrent)

add_library(launcher_miniz STATIC
    third_party/miniz/miniz.c third_party/miniz/miniz_tdef.c
    third_party/miniz/miniz_tinfl.c third_party/miniz/miniz_zip.c)
target_include_directories(launcher_miniz PUBLIC third_party/miniz)
target_compile_definitions(launcher_miniz PRIVATE _CRT_SECURE_NO_WARNINGS)

set(LAUNCHER_SOURCES src/Launcher.h src/Launcher.cpp src/Catalog.h src/Catalog.cpp
    src/Game.h src/Game.cpp src/Updater.h src/Updater.cpp src/Content.h src/Content.cpp resources/launcher.qrc)

qt_add_executable(AILauncher WIN32 MACOSX_BUNDLE
    src/main.cpp ${LAUNCHER_SOURCES})
target_link_libraries(AILauncher PRIVATE Qt6::Widgets Qt6::Network Qt6::Svg Qt6::Concurrent launcher_miniz)
target_compile_definitions(AILauncher PRIVATE APP_VERSION="${PROJECT_VERSION}")
set_target_properties(AILauncher PROPERTIES
    OUTPUT_NAME "AI Launcher"
    MACOSX_BUNDLE_BUNDLE_NAME "AI Launcher"
    MACOSX_BUNDLE_GUI_IDENTIFIER "org.ailauncher.desktop"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}")
if(WIN32)
    enable_language(RC)
    configure_file(packaging/windows/app.rc.in ${CMAKE_CURRENT_BINARY_DIR}/app.rc @ONLY)
    target_sources(AILauncher PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/app.rc)
elseif(APPLE)
    target_sources(AILauncher PRIVATE resources/ai-launcher.icns)
    set_source_files_properties(resources/ai-launcher.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(AILauncher PROPERTIES MACOSX_BUNDLE_ICON_FILE ai-launcher.icns)
endif()
include(GNUInstallDirs)
if(WIN32)
    set(CMAKE_INSTALL_BINDIR ".")
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION ".")
    include(InstallRequiredSystemLibraries)
endif()
install(TARGETS AILauncher BUNDLE DESTINATION . RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
include(CTest)
if(BUILD_TESTING)
    add_executable(launcher_base_test tests/base_test.cpp ${LAUNCHER_SOURCES})
    target_include_directories(launcher_base_test PRIVATE src)
    target_link_libraries(launcher_base_test PRIVATE Qt6::Widgets Qt6::Network Qt6::Svg Qt6::Concurrent launcher_miniz)
    target_compile_definitions(launcher_base_test PRIVATE APP_VERSION="${PROJECT_VERSION}")
    add_test(NAME launcher_base COMMAND launcher_base_test)
    set_tests_properties(launcher_base PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
if(UNIX AND NOT APPLE)
    install(FILES resources/logo.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps RENAME ai-launcher.png)
    install(FILES packaging/linux/ai-launcher.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    set(CPACK_GENERATOR "DEB")
    set(CPACK_PACKAGE_NAME "ai-launcher")
    set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
    set(CPACK_PACKAGE_CONTACT "AI Launcher maintainers")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "AI Launcher for Minecraft")
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "qt6-qpa-plugins")
    set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
    include(CPack)
endif()
