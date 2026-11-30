cmake_minimum_required(VERSION 3.16)
project(ForgeWatch VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
include(CTest)
include(cmake/Sanitizers.cmake)

find_package(Threads REQUIRED)
find_package(SQLite3 REQUIRED)

FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_Declare(
    spdlog
    URL https://github.com/gabime/spdlog/archive/refs/tags/v1.14.1.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_Declare(
    ftxui
    URL https://github.com/ArthurSonzogni/FTXUI/archive/refs/tags/v5.0.0.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_MakeAvailable(nlohmann_json spdlog ftxui googletest)

add_library(forgewatch_lib STATIC
    src/core/machine_registry.cpp
    src/simulation/sensor_generator.cpp
    src/simulation/fault_injector.cpp
    src/monitoring/fault_detector.cpp
    src/monitoring/trend_analyzer.cpp
    src/monitoring/alert_manager.cpp
    src/monitoring/health_monitor.cpp
    src/processing/processing_engine.cpp
    src/networking/message_parser.cpp
    src/networking/tcp_server.cpp
    src/networking/udp_receiver.cpp
    src/storage/database.cpp
    src/storage/persistence_manager.cpp
    src/ui/cli_handler.cpp
    src/ui/dashboard.cpp
)

target_include_directories(forgewatch_lib
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_options(forgewatch_lib PRIVATE -Wall -Wextra -Wpedantic)
forgewatch_apply_sanitizers(forgewatch_lib)
target_link_libraries(forgewatch_lib
    PUBLIC
        Threads::Threads
        SQLite::SQLite3
        nlohmann_json::nlohmann_json
        spdlog::spdlog
        ftxui::screen
        ftxui::dom
        ftxui::component
)

add_executable(forgewatch apps/forgewatch_server.cpp)
target_compile_options(forgewatch PRIVATE -Wall -Wextra -Wpedantic)
forgewatch_apply_sanitizers(forgewatch)
target_link_libraries(forgewatch PRIVATE forgewatch_lib)

add_executable(forgewatch_sim apps/forgewatch_sim.cpp)
target_compile_options(forgewatch_sim PRIVATE -Wall -Wextra -Wpedantic)
forgewatch_apply_sanitizers(forgewatch_sim)
target_link_libraries(forgewatch_sim PRIVATE forgewatch_lib)

add_executable(forgewatch_bench tests/stress/benchmark.cpp)
target_compile_options(forgewatch_bench PRIVATE -Wall -Wextra -Wpedantic)
forgewatch_apply_sanitizers(forgewatch_bench)
target_link_libraries(forgewatch_bench PRIVATE forgewatch_lib)

if(BUILD_TESTING)
    include(GoogleTest)
    add_executable(forgewatch_tests
        tests/unit/test_core.cpp
        tests/unit/test_monitoring.cpp
        tests/unit/test_processing.cpp
        tests/unit/test_networking.cpp
        tests/unit/test_storage.cpp
        tests/integration/test_pipeline.cpp
    )
    target_compile_options(forgewatch_tests PRIVATE -Wall -Wextra -Wpedantic)
    forgewatch_apply_sanitizers(forgewatch_tests)
    target_link_libraries(forgewatch_tests PRIVATE forgewatch_lib GTest::gtest_main)
    gtest_discover_tests(forgewatch_tests)
endif()
