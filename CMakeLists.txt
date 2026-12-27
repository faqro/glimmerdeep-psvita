cmake_minimum_required(VERSION 3.21)
project(glimmerdeep_psvita VERSION 1.11.10 LANGUAGES C CXX)

if(NOT VITA)
    message(FATAL_ERROR "Configure with the Vita toolchain file: -DCMAKE_TOOLCHAIN_FILE=cmake/VitaToolchain.cmake (VITASDK must be set)")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Wiistero: the vita-armv7 pack. Either an already unpacked pack (for example a local build of faqro/wiistero-homebrew:
# `cmake --build <build> --target wiistero_pack`, then pass <build>/wiistero-core/pack/stage as WIISTERO_PACK_DIR), or the
# pre-built pack of the faqro/wiistero-homebrew release (downloaded and checked against the SHA-256 below).
set(WIISTERO_TAG    "v0.27.0a10" CACHE STRING "Release tag of faqro/wiistero-homebrew to use")
set(WIISTERO_SHA256 "935f1a2ac3fe994035e6366ccd59dee4fdaa83dd29496f78f8adf811be8efe5e" CACHE STRING "SHA-256 of that release's vita-armv7 archive")
set(WIISTERO_PACK_DIR "" CACHE PATH "An already unpacked vita-armv7 pack to use instead of downloading one")
if(WIISTERO_PACK_DIR)
    find_package(wiistero CONFIG REQUIRED PATHS "${WIISTERO_PACK_DIR}/cmake" NO_DEFAULT_PATH)
else()
    include(cmake/WiisteroFetch.cmake)
    wiistero_use_prebuilt(TARGET vita-armv7 GIT https://github.com/faqro/wiistero-homebrew
                          TAG ${WIISTERO_TAG} SHA256 ${WIISTERO_SHA256})
endif()

file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets_gen/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets_gen/*.c")

add_executable(glimmerdeep ${GAME_SOURCES})
target_include_directories(glimmerdeep PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets_gen")
target_compile_options(glimmerdeep PRIVATE
    -O3 -Wall -Wextra -Wno-unused-parameter -fno-rtti)
target_link_libraries(glimmerdeep PRIVATE wiistero::wiistero
    SceCtrl_stub SceTouch_stub SceDisplay_stub SceAudio_stub SceSysmem_stub SceKernelThreadMgr_stub SceAppMgr_stub
    SceKernelModulemgr_stub SceIofilemgr_stub SceRtc_stub SceProcessmgr_stub SceCommonDialog_stub m)

include("$ENV{VITASDK}/share/vita.cmake")
set(VITA_TITLE_ID "GLMD00001" CACHE STRING "Vita title ID (4 capital letters + 5 digits)")
set(VITA_APP_VERSION "01.11" CACHE STRING "Vita app version (MM.mm)")
vita_create_self(glimmerdeep.self glimmerdeep)
set(VPK_EXTRA "")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/icon0.png")
    list(APPEND VPK_EXTRA FILE "${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/icon0.png" sce_sys/icon0.png)
endif()
foreach(la bg.png startup.png template.xml)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/livearea/contents/${la}")
        list(APPEND VPK_EXTRA FILE "${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/livearea/contents/${la}" sce_sys/livearea/contents/${la})
    endif()
endforeach()
vita_create_vpk(glimmerdeep.vpk ${VITA_TITLE_ID} glimmerdeep.self
    VERSION ${VITA_APP_VERSION} NAME "Glimmerdeep" ${VPK_EXTRA})
