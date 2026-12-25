
if (WIN32)
    if ("${MSYS2_CLANG}" STREQUAL "")
        message(${RFF_HELP_MSYS2})
        message(FATAL_ERROR "Configuration aborted.")
    else ()
        set(CLANG64_DIRS "${MSYS2_CLANG}")
        set(CLANG64_LIBS "${MSYS2_CLANG}/lib")
    endif ()
endif ()


add_subdirectory(${CMAKE_SOURCE_DIR}/extern/vulkan-helper/src/vulkan-helper)

target_link_libraries(RFF PRIVATE
        # Vulkan Helper
        vulkan-helper
)

target_include_directories(RFF PRIVATE
        # extern sources
        ${CMAKE_SOURCE_DIR}/extern
        # extern sources
        ${CMAKE_SOURCE_DIR}/extern/imgui
        # clang include dirs
        ${CMAKE_SOURCE_DIR}/include
        # vulkan-helper include dirs
        ${CMAKE_SOURCE_DIR}/extern/vulkan-helper/include
        # srpc-module include dirs
        ${CMAKE_SOURCE_DIR}/extern/srpc-module/include
        # vma include dirs
        ${CMAKE_SOURCE_DIR}/extern/vma/include
)
if (WIN32)
    target_link_libraries(
            RFF PRIVATE
            # GMP Linker
            ${CLANG64_LIBS}/libgmp.a
            # OpenCV Linkers
            ${CLANG64_LIBS}/libopencv_core4110.dll.a
            ${CLANG64_LIBS}/libopencv_imgcodecs4110.dll.a
            ${CLANG64_LIBS}/libopencv_imgproc4110.dll.a
            ${CLANG64_LIBS}/libopencv_videoio4110.dll.a
            ${CLANG64_LIBS}/libopencv_highgui4110.dll.a
    )

    # FFmpeg for Windows, which contains bin, include and lib
    set(FFMPEG_ROOT "${MSYS2_CLANG}" CACHE PATH "FFmpeg directory for Windows")
    if (EXISTS "${FFMPEG_ROOT}/include/libavcodec/avcodec.h" AND EXISTS "${FFMPEG_ROOT}/lib/libavcodec.dll.a")
        set(FFMPEG_FOUND TRUE)
        set(FFMPEG_LIBRARIES
                ${FFMPEG_ROOT}/lib/libavcodec.dll.a
                ${FFMPEG_ROOT}/lib/libavformat.dll.a
                ${FFMPEG_ROOT}/lib/libavutil.dll.a
        )
        set(FFMPEG_INCLUDE_DIRS ${FFMPEG_ROOT}/include)
    endif ()


    target_include_directories(RFF PRIVATE
            # clang include dirs
            ${CLANG64_DIRS}/include
            # opencv4 include dirs
            ${CLANG64_DIRS}/include/opencv4
    )
elseif (APPLE)
    target_link_libraries(RFF PRIVATE "-framework Cocoa")
    # TODO non compilable
    message(FATAL_ERROR "selected platform is not supported")
elseif (UNIX)

    macro(find_static_library OUT_VAR LIB_NAME)
        find_library(${OUT_VAR}
                NAMES lib${LIB_NAME}.a
                PATHS
                /usr/local/lib
                /usr/lib
                /usr/lib/x86_64-linux-gnu
                REQUIRED
        )
    endmacro()

    find_package(OpenCV REQUIRED)
    find_package(PkgConfig REQUIRED)

    pkg_check_modules(GTK3 REQUIRED gtk+-3.0)
    pkg_check_modules(FFMPEG
            libavcodec
            libavformat
            libavutil
    )

    target_link_directories(RFF PRIVATE ${GTK3_LIBRARY_DIRS})
    target_compile_options(RFF PRIVATE ${GTK3_CFLAGS_OTHER})

    if(NOT DEFINED GMP_STATIC)
        message("GMP_STATIC is not set. finding gmp...")
        find_static_library(GMP_STATIC gmp)
    endif()
    message("GMP_STATIC path is ${GMP_STATIC}")

    target_link_libraries(RFF PRIVATE
            # GMP Linker
            ${GMP_STATIC}
            # gtk libraries
            ${GTK3_LIBRARIES}
            # OpenCV Linkers
            ${OpenCV_LIBS}
    )
    target_include_directories(RFF PRIVATE
            # opencv4 include dirs
            ${OpenCV_INCLUDE_DIRS}
            # gtk
            ${GTK3_INCLUDE_DIRS}
    )

endif ()

# The video is encoded by NVENC through FFmpeg. OpenCV is used if FFmpeg is not found.
if (FFMPEG_FOUND)
    message(STATUS "FFmpeg is found. NVENC is Enabled.")
    target_sources(RFF PRIVATE
            ${CMAKE_SOURCE_DIR}/src/rff2/app/CudaApi.cpp
            ${CMAKE_SOURCE_DIR}/src/rff2/app/NvencVideoEncoder.cpp
    )
    target_compile_definitions(RFF PRIVATE RFF_USE_NVENC)
    target_include_directories(RFF PRIVATE ${FFMPEG_INCLUDE_DIRS})
    target_link_directories(RFF PRIVATE ${FFMPEG_LIBRARY_DIRS})
    target_link_libraries(RFF PRIVATE ${FFMPEG_LIBRARIES} ${CMAKE_DL_LIBS})
else ()
    message(STATUS "FFmpeg is not found. NVENC is Disabled.")
endif ()

include(FetchContent)

FetchContent_Declare(
        nfd
        GIT_REPOSITORY https://github.com/btzy/nativefiledialog-extended.git
        GIT_TAG master
)

FetchContent_MakeAvailable(nfd)

target_link_libraries(RFF PRIVATE nfd)