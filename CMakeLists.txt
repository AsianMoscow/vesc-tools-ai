cmake_minimum_required(VERSION 3.24)
project(motor_cli VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

option(MOTOR_CLI_BUILD_TESTS "Build unit tests" ON)

set(UPSTREAM_DIR "${CMAKE_SOURCE_DIR}/upstream/vesc_tool")
if(NOT EXISTS "${UPSTREAM_DIR}/commands.cpp")
    message(FATAL_ERROR "upstream/vesc_tool submodule is missing. Run: git submodule update --init --recursive")
endif()

# Resolve pinned upstream commit for version output.
execute_process(
    COMMAND git -C "${UPSTREAM_DIR}" rev-parse HEAD
    OUTPUT_VARIABLE MOTOR_CLI_UPSTREAM_COMMIT
    OUTPUT_STRIP_TRAILING_WHITESPACE
    RESULT_VARIABLE GIT_RC
)
if(NOT GIT_RC EQUAL 0 OR MOTOR_CLI_UPSTREAM_COMMIT STREQUAL "")
    set(MOTOR_CLI_UPSTREAM_COMMIT "")
endif()

# ---------------------------------------------------------------------------
# Generate patched copies of the minimal non-GUI upstream subset.
# The submodule itself is never modified.
# ---------------------------------------------------------------------------
set(GEN_DIR "${CMAKE_BINARY_DIR}/generated")
set(GEN_UPSTREAM "${GEN_DIR}/upstream")
file(MAKE_DIRECTORY "${GEN_UPSTREAM}")
set(UPSTREAM_SUBSET
    configparam.h configparam.cpp configparams.h configparams.cpp
    datatypes.h datatypes.cpp tcphub.h commands.h commands.cpp
    packet.h packet.cpp vbytearray.h vbytearray.cpp
)
foreach(f IN LISTS UPSTREAM_SUBSET)
    configure_file("${UPSTREAM_DIR}/${f}" "${GEN_UPSTREAM}/${f}" COPYONLY)
endforeach()

foreach(patch_file
    "${CMAKE_SOURCE_DIR}/patches/upstream/0001-decouple-configparams-from-gui.patch"
    "${CMAKE_SOURCE_DIR}/patches/upstream/0002-decouple-datatypes-icon-from-theme.patch")
    execute_process(
        COMMAND git apply --unsafe-paths --directory=${GEN_UPSTREAM} --whitespace=nowarn "${patch_file}"
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        RESULT_VARIABLE PATCH_RC
        ERROR_VARIABLE PATCH_ERR
    )
    if(NOT PATCH_RC EQUAL 0)
        message(FATAL_ERROR "Failed to apply ${patch_file} to generated upstream copy: ${PATCH_ERR}")
    endif()
endforeach()

# ---------------------------------------------------------------------------
# Embed upstream firmware configuration metadata XML files into the binary.
# ---------------------------------------------------------------------------
file(GLOB CONFIG_DIRS LIST_DIRECTORIES true "${UPSTREAM_DIR}/res/config/*")
set(QRC_CONTENT "<RCC>\n<qresource prefix=\"/\">\n")
foreach(d IN LISTS CONFIG_DIRS)
    if(IS_DIRECTORY "${d}")
        get_filename_component(ver "${d}" NAME)
        foreach(xml parameters_mcconf.xml parameters_appconf.xml info.xml)
            if(EXISTS "${d}/${xml}")
                file(TO_CMAKE_PATH "${d}/${xml}" xml_path)
                string(APPEND QRC_CONTENT "  <file alias=\"config/${ver}/${xml}\">${xml_path}</file>\n")
            endif()
        endforeach()
    endif()
endforeach()
string(APPEND QRC_CONTENT "</qresource>\n</RCC>\n")
file(WRITE "${GEN_DIR}/config_resources.qrc" "${QRC_CONTENT}")

# ---------------------------------------------------------------------------
# Dependencies
# ---------------------------------------------------------------------------
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Network SerialPort)

set(UPSTREAM_SOURCES
    "${GEN_UPSTREAM}/configparam.cpp"
    "${GEN_UPSTREAM}/configparams.cpp"
    "${GEN_UPSTREAM}/datatypes.cpp"
    "${GEN_UPSTREAM}/commands.cpp"
    "${GEN_UPSTREAM}/packet.cpp"
    "${GEN_UPSTREAM}/vbytearray.cpp"
    "${UPSTREAM_DIR}/lzokay/lzokay.cpp"
)

set(APP_SOURCES
    src/main.cpp
    src/core/Error.cpp
    src/core/Json.cpp
    src/core/Schema.cpp
    src/transport/Transport.h
    src/transport/SerialTransport.cpp
    src/upstream_adapter/UpstreamShims.cpp
    src/upstream_adapter/DeviceSession.cpp
    src/configuration/ConfigService.cpp
    src/history/HistoryService.cpp
    src/cli/App.cpp
)

add_library(motor_cli_upstream STATIC ${UPSTREAM_SOURCES} "${GEN_UPSTREAM}/commands.h" "${GEN_UPSTREAM}/packet.h" "${GEN_UPSTREAM}/configparams.h" "${GEN_UPSTREAM}/configparam.h")
target_include_directories(motor_cli_upstream PUBLIC
    "${GEN_UPSTREAM}"
    "${CMAKE_SOURCE_DIR}/shim"
    "${UPSTREAM_DIR}"
    "${UPSTREAM_DIR}/lzokay"
)
target_link_libraries(motor_cli_upstream PUBLIC Qt6::Core Qt6::Network)
target_compile_definitions(motor_cli_upstream PUBLIC
    QT_NO_CAST_FROM_ASCII_DISABLED
    VT_VERSION=8.00
    VT_CONFIG_VERSION=4
)
if(NOT MSVC)
    target_compile_options(motor_cli_upstream PRIVATE -Wno-deprecated-declarations -Wno-unused-parameter)
endif()

add_executable(motor-cli
    ${APP_SOURCES}
    "${GEN_DIR}/config_resources.qrc"
    shim/utility.h
)
target_include_directories(motor-cli PRIVATE
    "${CMAKE_SOURCE_DIR}/src"
    "${CMAKE_SOURCE_DIR}/src/core"
    "${CMAKE_SOURCE_DIR}/src/cli"
    "${CMAKE_SOURCE_DIR}/src/transport"
    "${CMAKE_SOURCE_DIR}/src/upstream_adapter"
    "${CMAKE_SOURCE_DIR}/src/configuration"
    "${CMAKE_SOURCE_DIR}/src/history"
    "${GEN_UPSTREAM}"
    "${UPSTREAM_DIR}"
    "${UPSTREAM_DIR}/lzokay"
    "${CMAKE_SOURCE_DIR}/shim"
)
target_link_libraries(motor-cli PRIVATE motor_cli_upstream Qt6::Core Qt6::Network Qt6::SerialPort)
target_compile_definitions(motor-cli PRIVATE
    MOTOR_CLI_VERSION="${PROJECT_VERSION}"
)
if(NOT MOTOR_CLI_UPSTREAM_COMMIT STREQUAL "")
    target_compile_definitions(motor-cli PRIVATE MOTOR_CLI_UPSTREAM_COMMIT="${MOTOR_CLI_UPSTREAM_COMMIT}")
endif()
if(WIN32 AND NOT MSVC)
    target_link_options(motor-cli PRIVATE -Wl,/subsystem:console)
endif()
set_target_properties(motor-cli PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

if(WIN32)
    function(motor_cli_deploy_qt target)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:Qt6::Core>
                $<TARGET_FILE:Qt6::Network>
                $<TARGET_FILE:Qt6::SerialPort>
                $<TARGET_FILE_DIR:${target}>
            COMMENT "Copying Qt runtime DLLs next to ${target}"
            VERBATIM
        )
    endfunction()
    motor_cli_deploy_qt(motor-cli)
endif()

if(MOTOR_CLI_BUILD_TESTS)
    enable_testing()
    add_executable(motor-cli-tests
        tests/test_main.cpp
        src/core/Error.cpp
        src/core/Json.cpp
        src/core/Schema.cpp
        src/transport/Transport.h
        src/transport/SerialTransport.cpp
        src/upstream_adapter/DeviceSession.cpp
        src/upstream_adapter/UpstreamShims.cpp
        src/configuration/ConfigService.cpp
        src/history/HistoryService.cpp
        "${GEN_DIR}/config_resources.qrc"
    )
    target_include_directories(motor-cli-tests PRIVATE
        "${CMAKE_SOURCE_DIR}/src"
        "${CMAKE_SOURCE_DIR}/src/core"
        "${CMAKE_SOURCE_DIR}/src/transport"
        "${CMAKE_SOURCE_DIR}/src/upstream_adapter"
        "${CMAKE_SOURCE_DIR}/src/configuration"
        "${CMAKE_SOURCE_DIR}/src/history"
        "${GEN_UPSTREAM}"
        "${UPSTREAM_DIR}"
        "${UPSTREAM_DIR}/lzokay"
        "${CMAKE_SOURCE_DIR}/shim"
    )
    target_link_libraries(motor-cli-tests PRIVATE motor_cli_upstream Qt6::Core Qt6::Network Qt6::SerialPort)
    if(WIN32)
        motor_cli_deploy_qt(motor-cli-tests)
    endif()
    target_compile_definitions(motor-cli-tests PRIVATE
        MOTOR_CLI_PATH="$<TARGET_FILE:motor-cli>"
        MOTOR_CLI_UPSTREAM_COMMIT="${MOTOR_CLI_UPSTREAM_COMMIT}"
        UPSTREAM_DIR="${UPSTREAM_DIR}"
    )
    add_test(NAME motor-cli-tests COMMAND motor-cli-tests)
endif()
