include(FetchContent)

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(MPV_ARCH x86_64)
elseif(CMAKE_SIZEOF_VOID_P EQUAL 4)
    set(MPV_ARCH i686)
else()
    message(FATAL_ERROR "Unsupported architecture for libmpv")
endif()

set(MPV_ROOT "${CMAKE_BINARY_DIR}/mpv-${MPV_ARCH}")

if(NOT EXISTS "${MPV_ROOT}/libmpv.dll.a")
    set(MPV_ARCHIVE "mpv-dev-${MPV_ARCH}-20261204-git-97f1d50712.7z")

    file(DOWNLOAD
        "https://github.com/shinchiro/mpv-winbuild-cmake/releases/download/20261204/${MPV_ARCHIVE}"
        "${CMAKE_BINARY_DIR}/${MPV_ARCHIVE}"
        SHOW_PROGRESS
        STATUS MPV_DOWNLOAD_STATUS
    )

    list(GET MPV_DOWNLOAD_STATUS 0 MPV_DOWNLOAD_RESULT)

    if(NOT MPV_DOWNLOAD_RESULT EQUAL 0)
        list(GET MPV_DOWNLOAD_STATUS 1 MPV_DOWNLOAD_ERROR)
        message(FATAL_ERROR "Failed to download libmpv: ${MPV_DOWNLOAD_ERROR}")
    endif()

    file(MAKE_DIRECTORY "${MPV_ROOT}")

    file(ARCHIVE_EXTRACT
        INPUT "${CMAKE_BINARY_DIR}/${MPV_ARCHIVE}"
        DESTINATION "${MPV_ROOT}"
    )
endif()

add_library(libmpv INTERFACE)

target_include_directories(libmpv INTERFACE
    "${MPV_ROOT}/include"
)

target_link_libraries(libmpv INTERFACE
    "${MPV_ROOT}/libmpv.dll.a"
)