cmake_minimum_required(VERSION 3.16)

project(instrument-cluster VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(CLUSTER_BUILD_TESTS "Build the DBC decoder tests" ON)
option(CLUSTER_WITH_QTSERIALBUS "Add the --plugin option using QtSerialBus, if available" ON)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "SocketCAN is Linux only")
endif()

# DBC reader: plain C++, no Qt, so it can be tested and reused on its own.
add_library(dbc STATIC src/can/dbc.cpp src/can/dbc.h)
target_include_directories(dbc PUBLIC src)
target_compile_options(dbc PRIVATE -Wall -Wextra -Wpedantic)

find_package(Qt6 6.2 REQUIRED COMPONENTS Core Gui Qml Quick)
if(CLUSTER_WITH_QTSERIALBUS)
    find_package(Qt6 QUIET COMPONENTS SerialBus)
endif()

set(CMAKE_AUTOMOC ON)

add_executable(cluster
    src/main.cpp
    src/can/can_source.h
    src/can/socketcan_source.cpp
    src/can/socketcan_source.h
    src/cluster/fault_list.cpp
    src/cluster/fault_list.h
    src/cluster/vehicle.cpp
    src/cluster/vehicle.h
)

qt_add_resources(cluster "cluster_qml"
    PREFIX "/"
    FILES
        qml/Main.qml
        qml/Theme.js
        qml/Icons.js
        qml/Dial.qml
        qml/SegmentBar.qml
        qml/Telltale.qml
        qml/GearDisplay.qml
        qml/FaultPanel.qml
        qml/MessageBanner.qml
        qml/InfoStrip.qml
        dbc/cluster.dbc
)

target_link_libraries(cluster PRIVATE dbc Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
target_compile_definitions(cluster PRIVATE
    QT_NO_KEYWORDS
    CLUSTER_VERSION="${PROJECT_VERSION}"
)
target_compile_options(cluster PRIVATE -Wall -Wextra -Wpedantic)

if(TARGET Qt6::SerialBus)
    target_sources(cluster PRIVATE src/can/qcanbus_source.cpp src/can/qcanbus_source.h)
    target_link_libraries(cluster PRIVATE Qt6::SerialBus)
    target_compile_definitions(cluster PRIVATE CLUSTER_HAVE_QTSERIALBUS)
    message(STATUS "QtSerialBus found: --plugin enabled")
endif()

install(TARGETS cluster RUNTIME DESTINATION bin)

if(CLUSTER_BUILD_TESTS)
    enable_testing()
    add_executable(dbc_test tests/dbc_test.cpp)
    target_link_libraries(dbc_test PRIVATE dbc)
    target_compile_definitions(dbc_test PRIVATE CLUSTER_DBC_PATH="${CMAKE_CURRENT_SOURCE_DIR}/dbc/cluster.dbc")
    target_compile_options(dbc_test PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME dbc_decoding COMMAND dbc_test)
endif()
