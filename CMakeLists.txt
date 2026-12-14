cmake_minimum_required(VERSION 3.19)

project(GigabyteRGBController
    VERSION 0.1.1
    DESCRIPTION "RGB Fusion 2.0 lighting control for Gigabyte motherboards on Linux"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

include(GNUInstallDirs)

find_package(Qt6 6.5.3 REQUIRED COMPONENTS
    Core DBus Gui LinguistTools Qml Quick QuickControls2 QuickLayouts)
qt_standard_project_setup(REQUIRES 6.5)

if(QT_KNOWN_POLICY_QTP0004)
    qt_policy(SET QTP0004 NEW)
endif()

qt_add_executable(GigabyteRGBController
    src/main.cpp
    src/Localization.cpp
    src/Localization.h
    src/UiPreferences.cpp
    src/UiPreferences.h
    src/HidRawDevice.cpp
    src/HidRawDevice.h
    src/RgbFusion2.cpp
    src/RgbFusion2.h
    src/LampArray.cpp
    src/LampArray.h
    src/Config.cpp
    src/Config.h
    src/Controller.cpp
    src/Controller.h
)

# Theme is a QML singleton; without this the generated qmldir omits the
# `singleton` keyword and every `Theme.x` reference fails to resolve.
set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# The QML import scan exists to link static QML plugins into the binary. Against
# a shared Qt those plugin targets are not exported at all, so the scan finds
# nothing to link and only emits a warning per plugin - skip it there, but keep
# it for a static Qt, where it is load-bearing.
if(QT6_IS_SHARED_LIBS_BUILD)
    set(grc_import_scan NO_IMPORT_SCAN)
endif()

set(grc_qml_files
        qml/Main.qml
        qml/Theme.qml
        qml/TitleBar.qml
        qml/WindowButton.qml
        qml/WindowResizeBorder.qml
        qml/Card.qml
        qml/ModalCard.qml
        qml/PillButton.qml
        qml/ToggleSwitch.qml
        qml/ToolTipBubble.qml
        qml/LabelledSlider.qml
        qml/EffectGlyph.qml
        qml/EffectButton.qml
        qml/EffectRail.qml
        qml/EffectSettings.qml
        qml/ColorWheel.qml
        qml/ColorFields.qml
        qml/Swatches.qml
        qml/ZoneBar.qml
        qml/ProfileBar.qml
        qml/LampArrayPage.qml
        qml/SettingsPage.qml
)
# Keep all resources beside the module's qmldir, including the Theme
# singleton. Qt 6.5–6.7 do not generate implicit-import qmldir files.
foreach(qml_file IN LISTS grc_qml_files)
    get_filename_component(qml_name "${qml_file}" NAME)
    set_source_files_properties("${qml_file}" PROPERTIES QT_RESOURCE_ALIAS "${qml_name}")
endforeach()

qt_add_qml_module(GigabyteRGBController
    URI GigabyteRGBController
    VERSION 1.0
    ${grc_import_scan}
    OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/qml_module/GigabyteRGBController
    QML_FILES ${grc_qml_files}
)

qt_add_translations(GigabyteRGBController
    TS_FILES
        i18n/grc_en_US.ts
        i18n/grc_ru_RU.ts
        i18n/grc_zh_CN.ts
    RESOURCE_PREFIX /i18n
    LUPDATE_OPTIONS -locations relative
    LRELEASE_OPTIONS -nounfinished
)

target_link_libraries(GigabyteRGBController PRIVATE
    Qt6::Core Qt6::DBus Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2)

target_compile_options(GigabyteRGBController PRIVATE -Wall -Wextra)

# Reaches --version and the title bar; keeping it out of the source means the
# project version is stated in exactly one place.
target_compile_definitions(GigabyteRGBController PRIVATE
    GRC_VERSION="${PROJECT_VERSION}")

install(TARGETS GigabyteRGBController RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(FILES desktop/GigabyteRGBController.desktop DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
install(FILES icons/GigabyteRGBController.svg
        DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps")

option(GRC_INSTALL_SYSTEM_INTEGRATION "Install udev rules and systemd units" ON)
set(GRC_UDEV_RULESDIR lib/udev/rules.d CACHE PATH "Install directory for udev rules")
set(GRC_SYSTEMD_DIR lib/systemd CACHE PATH "Install directory for systemd units")
if(GRC_INSTALL_SYSTEM_INTEGRATION)
    set(GRC_INSTALLED_EXECUTABLE "${CMAKE_INSTALL_FULL_BINDIR}/GigabyteRGBController")
    # The uaccess rule must load before systemd's 73-seat-late.rules.
    install(FILES udev/70-rgbfusion2.rules DESTINATION "${GRC_UDEV_RULESDIR}"
            COMPONENT system-integration)
    foreach(unit IN ITEMS GigabyteRGBController-restore.service GigabyteRGBController-resume@.service)
        configure_file("systemd/${unit}.in" "systemd/${unit}" @ONLY)
    endforeach()
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/systemd/GigabyteRGBController-restore.service"
            DESTINATION "${GRC_SYSTEMD_DIR}/user" COMPONENT system-integration)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/systemd/GigabyteRGBController-resume@.service"
            DESTINATION "${GRC_SYSTEMD_DIR}/system" COMPONENT system-integration)
endif()

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.5.3 REQUIRED COMPONENTS Test)
    add_executable(tst_protocol
        tests/tst_protocol.cpp
        src/RgbFusion2.cpp
        src/LampArray.cpp
        src/HidRawDevice.cpp
    )
    target_link_libraries(tst_protocol PRIVATE Qt6::Test Qt6::Gui)
    target_compile_options(tst_protocol PRIVATE -Wall -Wextra)
    add_test(NAME protocol COMMAND tst_protocol)

    # Config touches only QSettings and runs with QStandardPaths in test
    # mode, so it needs neither the hardware nor the user's real config.
    add_executable(tst_config
        tests/tst_config.cpp
        src/Config.cpp
        src/RgbFusion2.cpp
        src/HidRawDevice.cpp
        src/LampArray.cpp
    )
    target_link_libraries(tst_config PRIVATE Qt6::Test Qt6::Gui)
    target_compile_options(tst_config PRIVATE -Wall -Wextra)
    add_test(NAME config COMMAND tst_config)

    add_executable(tst_ui
        tests/tst_ui.cpp
        src/Localization.cpp
        src/UiPreferences.cpp
    )
    target_link_libraries(tst_ui PRIVATE Qt6::Test Qt6::Gui)
    # Packaging can remap __FILE__ for debug symbols.
    target_compile_definitions(tst_ui PRIVATE GRC_CATALOG_DIR="${CMAKE_CURRENT_SOURCE_DIR}/i18n")
    target_compile_options(tst_ui PRIVATE -Wall -Wextra)
    add_dependencies(tst_ui GigabyteRGBController)
    add_test(NAME ui COMMAND tst_ui)
endif()
