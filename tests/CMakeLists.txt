set(THERMAL_BACKEND_SOURCES
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/BackendCatalog.cpp
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/BackendCatalog.h
    ${PROJECT_SOURCE_DIR}/src/daemon/config/JsonCurveRepository.cpp
    ${PROJECT_SOURCE_DIR}/src/daemon/config/JsonCurveRepository.h
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/SystemInformation.cpp
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/SystemInformation.h
    ${PROJECT_SOURCE_DIR}/src/daemon/control/StatusMapping.cpp
    ${PROJECT_SOURCE_DIR}/src/daemon/control/StatusMapping.h
    ${PROJECT_SOURCE_DIR}/src/daemon/control/FanController.cpp
    ${PROJECT_SOURCE_DIR}/src/daemon/control/FanController.h
    ${PROJECT_SOURCE_DIR}/src/daemon/config/FanCurveConfig.cpp
    ${PROJECT_SOURCE_DIR}/src/daemon/config/FanCurveConfig.h
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/IFanBackend.h
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/HwmonBackend.cpp
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/HwmonBackend.h
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/IdeaPadBackend.cpp
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/IdeaPadBackend.h
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/ClevoBackend.cpp
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/ClevoBackend.h
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/NvidiaBackend.cpp
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/NvidiaBackend.h
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/ThermalZoneBackend.cpp
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/ThermalZoneBackend.h
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/ThinkPadBackend.cpp
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/ThinkPadBackend.h
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/MockBackend.cpp
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/MockBackend.h
)

qt_add_executable(linux-thermal-tests
    daemon/FanControllerTest.cpp
    daemon/FanControllerTest.h
    daemon/PlatformDetectionTest.cpp
    daemon/PlatformDetectionTest.h
    daemon/FanControllerTestSupport.h
    daemon/DaemonTestMain.cpp
    ${THERMAL_BACKEND_SOURCES}
)

target_include_directories(linux-thermal-tests PRIVATE
    ${PROJECT_SOURCE_DIR}/src/daemon
)

target_link_libraries(linux-thermal-tests PRIVATE
    LinuxThermalControl::ControlCore
    LinuxThermalControl::Common
    Qt6::Core
    Qt6::Test
)

target_compile_definitions(linux-thermal-tests PRIVATE
    QT_NO_CAST_FROM_ASCII
    QT_NO_CAST_TO_ASCII
    LINUX_THERMAL_DEFAULT_CURVE_SOURCE_PATH=\"${PROJECT_SOURCE_DIR}/config/default-fan-curve.yaml\"
)

qt_add_executable(temperature-sensor-selector-tests
    common/TemperatureSensorSelectorTest.cpp
)

target_link_libraries(temperature-sensor-selector-tests PRIVATE
    LinuxThermalControl::Common
    Qt6::Core
    Qt6::Test
)

target_compile_definitions(temperature-sensor-selector-tests PRIVATE
    QT_NO_CAST_FROM_ASCII
    QT_NO_CAST_TO_ASCII
)

qt_add_executable(hwmon-backend-tests
    daemon/HwmonBackendTest.cpp
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/HwmonBackend.cpp
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/HwmonBackend.h
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/IFanBackend.h
)

target_include_directories(hwmon-backend-tests PRIVATE
    ${PROJECT_SOURCE_DIR}/src/daemon
)

target_link_libraries(hwmon-backend-tests PRIVATE
    LinuxThermalControl::Common
    Qt6::Core
    Qt6::Test
)

target_compile_definitions(hwmon-backend-tests PRIVATE
    QT_NO_CAST_FROM_ASCII
    QT_NO_CAST_TO_ASCII
)


qt_add_executable(platform-backend-tests
    daemon/PlatformBackendTest.cpp
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/ThermalZoneBackend.cpp
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/ThermalZoneBackend.h
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/ThinkPadBackend.cpp
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/ThinkPadBackend.h
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/IdeaPadBackend.cpp
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/IdeaPadBackend.h
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/IFanBackend.h
)

target_include_directories(platform-backend-tests PRIVATE
    ${PROJECT_SOURCE_DIR}/src/daemon
)

target_link_libraries(platform-backend-tests PRIVATE
    LinuxThermalControl::Common
    Qt6::Core
    Qt6::Test
)

target_compile_definitions(platform-backend-tests PRIVATE
    QT_NO_CAST_FROM_ASCII
    QT_NO_CAST_TO_ASCII
)


add_library(fake-nvml SHARED
    daemon/FakeNvml.cpp
)
set_target_properties(fake-nvml PROPERTIES
    OUTPUT_NAME nvidia-ml
    PREFIX lib
)

qt_add_executable(nvidia-backend-tests
    daemon/NvidiaBackendTest.cpp
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/NvidiaBackend.cpp
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/NvidiaBackend.h
    ${PROJECT_SOURCE_DIR}/src/daemon/adapters/backends/IFanBackend.h
)

target_include_directories(nvidia-backend-tests PRIVATE
    ${PROJECT_SOURCE_DIR}/src/daemon
)

target_link_libraries(nvidia-backend-tests PRIVATE
    LinuxThermalControl::Common
    Qt6::Core
    Qt6::Test
)

target_compile_definitions(nvidia-backend-tests PRIVATE
    QT_NO_CAST_FROM_ASCII
    QT_NO_CAST_TO_ASCII
)


qt_add_executable(tray-controller-tests
    app/TrayControllerTest.cpp
    ${PROJECT_SOURCE_DIR}/src/app/platform/TrayController.cpp
    ${PROJECT_SOURCE_DIR}/src/app/platform/TrayController.h
)

target_include_directories(tray-controller-tests PRIVATE
    ${PROJECT_SOURCE_DIR}/src/app
)

target_link_libraries(tray-controller-tests PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    Qt6::Widgets
)

target_compile_definitions(tray-controller-tests PRIVATE
    QT_NO_CAST_FROM_ASCII
    QT_NO_CAST_TO_ASCII
)

qt_add_executable(linux-thermal-dbus-tests
    integration/MockDbusIntegrationTest.cpp
)

target_link_libraries(linux-thermal-dbus-tests PRIVATE
    LinuxThermalControl::Common
    Qt6::Core
    Qt6::DBus
    Qt6::Test
)

target_compile_definitions(linux-thermal-dbus-tests PRIVATE
    QT_NO_CAST_FROM_ASCII
    QT_NO_CAST_TO_ASCII
)

add_test(NAME linux-thermal-unit-tests COMMAND linux-thermal-tests)
add_test(NAME temperature-sensor-selector-unit-tests COMMAND temperature-sensor-selector-tests)
add_test(NAME hwmon-backend-unit-tests COMMAND hwmon-backend-tests)
add_test(NAME platform-backend-unit-tests COMMAND platform-backend-tests)
add_test(NAME nvidia-backend-unit-tests COMMAND nvidia-backend-tests)
add_test(NAME tray-controller-unit-tests COMMAND tray-controller-tests)
set_tests_properties(tray-controller-unit-tests PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)
set_tests_properties(nvidia-backend-unit-tests PROPERTIES
    ENVIRONMENT "THERMAL_CONTROL_NVML_LIBRARY=$<TARGET_FILE:fake-nvml>"
)
add_test(NAME packaging-maintainer-scripts-tests
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/packaging/PackagingScriptsTest.sh
)

add_test(NAME linux-thermal-single-instance-tests
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/integration/run-single-instance-test.sh
            $<TARGET_FILE:linux-thermal-control>
)

add_test(NAME linux-thermal-dbus-integration-tests
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/integration/run-mock-dbus-test.sh
            $<TARGET_FILE:linux-thermal-daemon>
            $<TARGET_FILE:linux-thermal-dbus-tests>
)

qt_add_executable(linux-thermal-ui-tests
    app/UiTestMain.cpp
)

target_link_libraries(linux-thermal-ui-tests PRIVATE
    Qt6::QuickTest
    LinuxThermalControl::Ui
    linux-thermal-uiplugin
    LinuxThermalControl::Client
    linux-thermal-clientplugin
)

target_compile_definitions(linux-thermal-ui-tests PRIVATE
    QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml"
)

add_test(NAME linux-thermal-ui-tests COMMAND linux-thermal-ui-tests)
set_tests_properties(linux-thermal-ui-tests PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
)

add_test(NAME linux-thermal-page-navigation-tests
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/integration/run-mock-dbus-test.sh
            $<TARGET_FILE:linux-thermal-daemon>
            $<TARGET_FILE:linux-thermal-control> --test-page-navigation
)
add_test(NAME linux-thermal-tray-lifecycle-tests
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/integration/run-mock-dbus-test.sh
            $<TARGET_FILE:linux-thermal-daemon>
            $<TARGET_FILE:linux-thermal-control> --test-tray-lifecycle
)
set_tests_properties(linux-thermal-page-navigation-tests linux-thermal-tray-lifecycle-tests
    PROPERTIES
        TIMEOUT 15
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;LINUX_THERMAL_FORCE_TRAY_FOR_TESTS=1"
)

qt_add_executable(linux-thermal-ui-preview
    app/UiPreview.cpp
    app/UiMotionCapture.cpp
    app/UiMotionCapture.h
)

target_link_libraries(linux-thermal-ui-preview PRIVATE
    Qt6::Test
    Qt6::Gui
    Qt6::Quick
    Qt6::QuickControls2
    LinuxThermalControl::Ui
    linux-thermal-uiplugin
    LinuxThermalControl::Client
    linux-thermal-clientplugin
)

add_executable(fan-curve-policy-tests
    domain/FanCurvePolicyTest.cpp
)
set_target_properties(fan-curve-policy-tests PROPERTIES AUTOMOC OFF AUTOUIC OFF)
target_link_libraries(fan-curve-policy-tests PRIVATE LinuxThermalControl::ControlCore)
add_test(NAME fan-curve-policy-unit-tests COMMAND fan-curve-policy-tests)

add_executable(duty-policy-tests
    domain/DutyPolicyTest.cpp
)
set_target_properties(duty-policy-tests PROPERTIES AUTOMOC OFF AUTOUIC OFF)
target_link_libraries(duty-policy-tests PRIVATE LinuxThermalControl::ControlCore)
add_test(NAME duty-policy-unit-tests COMMAND duty-policy-tests)


add_executable(fan-control-application-tests application/FanControlTest.cpp)
set_target_properties(fan-control-application-tests PROPERTIES AUTOMOC OFF AUTOUIC OFF)
target_link_libraries(fan-control-application-tests PRIVATE LinuxThermalControl::ControlCore)
add_test(NAME fan-control-application-tests COMMAND fan-control-application-tests)
