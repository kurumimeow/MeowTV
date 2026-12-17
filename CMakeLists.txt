cmake_minimum_required(VERSION 3.20)

project(MeowTV LANGUAGES CXX RC)

include(cmake/json.cmake)
include(cmake/curl.cmake)
include(cmake/imgui.cmake)
include(cmake/mpv.cmake)

set(SRC_DIR "${PROJECT_SOURCE_DIR}/src")

file(GLOB_RECURSE SRC_FILES
    CONFIGURE_DEPENDS
    "${SRC_DIR}/*.hpp"
    "${SRC_DIR}/*.cpp"
)

add_executable(${PROJECT_NAME}
    ${SRC_FILES}
)

target_compile_definitions(${PROJECT_NAME}
    PRIVATE
        NOMINMAX
        WIN32_LEAN_AND_MEAN
)

set_property(TARGET ${PROJECT_NAME} PROPERTY CXX_STANDARD 23)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
        nlohmann_json::nlohmann_json
        CURL::libcurl
        imgui
        opengl32
        gdi32
        user32
        libmpv
        dnsapi
)

add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${MPV_ROOT}/libmpv-2.dll"
    $<TARGET_FILE_DIR:${PROJECT_NAME}>
)

target_sources(${PROJECT_NAME}
    PRIVATE
        src/resources/MeowTV.rc
)