add_library(linux-thermal-control-core STATIC
    application/FanControl.cpp
    application/FanControl.h
    application/FanCurves.cpp
    application/FanCurves.h
    application/ports/CurveRepository.h
    application/ports/FanHardware.h
    application/ports/SystemInfoSource.h
    domain/DutyPolicy.cpp
    domain/DutyPolicy.h
    domain/FanCurvePolicy.cpp
    domain/FanCurvePolicy.h
)
add_library(LinuxThermalControl::ControlCore ALIAS linux-thermal-control-core)
set_target_properties(linux-thermal-control-core PROPERTIES
    AUTOMOC OFF
    AUTOUIC OFF
)
target_include_directories(linux-thermal-control-core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

qt_add_executable(linux-thermal-daemon
    adapters/BackendCatalog.cpp
    adapters/BackendCatalog.h
    config/JsonCurveRepository.cpp
    config/JsonCurveRepository.h
    adapters/SystemInformation.cpp
    adapters/SystemInformation.h
    control/StatusMapping.cpp
    control/StatusMapping.h
    control/FanController.cpp
    control/FanController.h
    config/FanCurveConfig.cpp
    config/FanCurveConfig.h
    service/FanService.cpp
    service/FanService.h
    adapters/backends/IFanBackend.h
    adapters/backends/HwmonBackend.cpp
    adapters/backends/HwmonBackend.h
    adapters/backends/IdeaPadBackend.cpp
    adapters/backends/IdeaPadBackend.h
    adapters/backends/ClevoBackend.cpp
    adapters/backends/ClevoBackend.h
    adapters/backends/NvidiaBackend.cpp
    adapters/backends/NvidiaBackend.h
    adapters/backends/ThermalZoneBackend.cpp
    adapters/backends/ThermalZoneBackend.h
    adapters/backends/ThinkPadBackend.cpp
    adapters/backends/ThinkPadBackend.h
    adapters/backends/MockBackend.cpp
    adapters/backends/MockBackend.h
    main.cpp
)

target_include_directories(linux-thermal-daemon PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(linux-thermal-daemon PRIVATE
    LinuxThermalControl::Common
    LinuxThermalControl::ControlCore
    Qt6::Core
    Qt6::DBus
)

target_compile_definitions(linux-thermal-daemon PRIVATE
    QT_NO_CAST_FROM_ASCII
    QT_NO_CAST_TO_ASCII
    LINUX_THERMAL_DEFAULT_CURVE_SOURCE_PATH=\"${PROJECT_SOURCE_DIR}/config/default-fan-curve.yaml\"
)

install(TARGETS linux-thermal-daemon
    RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/linux-thermal-control
)
