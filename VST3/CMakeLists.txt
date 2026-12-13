cmake_minimum_required(VERSION 3.14.0)

# arm64 (Apple silicon) needs macOS 11 at least
if(CMAKE_OSX_ARCHITECTURES MATCHES "arm64" AND NOT CMAKE_OSX_ARCHITECTURES MATCHES "x86_64")
    set(CMAKE_OSX_DEPLOYMENT_TARGET 11.0 CACHE STRING "")
else()
    set(CMAKE_OSX_DEPLOYMENT_TARGET 10.14 CACHE STRING "")
endif()

set(vst3sdk_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../vst3sdk"
    CACHE PATH "Path to the VST3 SDK source tree")

if(NOT EXISTS "${vst3sdk_SOURCE_DIR}/CMakeLists.txt")
    # no SDK next to the repo: download the version this plugin was built and tested
    # with, pinned by commit hash (the v3.8.1_build_84 tag can move)
    message(STATUS "VST3 SDK not found at '${vst3sdk_SOURCE_DIR}', downloading it")
    include(FetchContent)
    FetchContent_Declare(vst3sdk
        GIT_REPOSITORY https://github.com/steinbergmedia/vst3sdk.git
        GIT_TAG 3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96
        GIT_SHALLOW ON)
    FetchContent_GetProperties(vst3sdk)
    if(NOT vst3sdk_POPULATED)
        FetchContent_Populate(vst3sdk)
    endif()
    set(vst3sdk_SOURCE_DIR "${vst3sdk_SOURCE_DIR}" CACHE PATH "" FORCE)
endif()

if(APPLE)
    set(_livecut_languages C CXX OBJCXX)
else()
    set(_livecut_languages C CXX)
endif()
project(Livecut VERSION 1.0.0 LANGUAGES ${_livecut_languages})

option(SMTG_ADD_VSTGUI "Build the VSTGUI editor (off = default host view)" ON)
if(NOT SMTG_ADD_VSTGUI)
    set(SMTG_ENABLE_VSTGUI_SUPPORT OFF)
endif()

set(SMTG_VSTGUI_ROOT "${vst3sdk_SOURCE_DIR}")
set(SMTG_ENABLE_VST3_HOSTING_EXAMPLES 0)
set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES 0)

# The SDK skips xcodebuild when XCODE_VERSION is set in the environment, but
# also needs the value as a CMake variable for its version check.
if(DEFINED ENV{XCODE_VERSION})
    set(XCODE_VERSION "$ENV{XCODE_VERSION}")
endif()

add_subdirectory(${vst3sdk_SOURCE_DIR} ${PROJECT_BINARY_DIR}/vst3sdk)
smtg_enable_vst3_sdk()

add_library(lcdsp
	../lib/BBCutter.cpp
	../lib/BBCutter.h
	../lib/BitCrusher.cpp
	../lib/BitCrusher.h
	../lib/Comb.cpp
	../lib/Comb.h
	../lib/DelayLine.cpp
	../lib/DelayLine.h
	../lib/FirstOrderLowpass.cpp
	../lib/FirstOrderLowpass.h
)

smtg_add_vst3plugin(Livecut
    source/version.h
    source/cids.h
    source/pids.h
    source/normplain.h
    source/paramdesc.h
    source/dspkernel.h
    source/parameter.cpp
    source/parameter.h
    source/processor.h
    source/processor.cpp
    source/controller.h
    source/controller.cpp
    source/editordelegate.cpp
    source/editordelegate.h
    source/entry.cpp
)

target_compile_features(Livecut
    PUBLIC
        cxx_std_17
)

#- VSTGUI Wanted ----
if(SMTG_ADD_VSTGUI)
	target_compile_definitions(Livecut
		PUBLIC
			LIVECUT_VSTGUI_SUPPORT
	)
    target_sources(Livecut
        PRIVATE
            resource/editor.uidesc
    )
    target_link_libraries(Livecut
        PRIVATE
            vstgui_support
    )
    smtg_target_add_plugin_resources(Livecut
        RESOURCES
            "resource/editor.uidesc"
            "resource/livecut_help.png"
    )
endif(SMTG_ADD_VSTGUI)
# -------------------

smtg_target_add_plugin_snapshots (Livecut
    RESOURCES
        resource/A5CBCDB2B9745B88A69760B164E92582_snapshot.png
        resource/A5CBCDB2B9745B88A69760B164E92582_snapshot_2.0x.png
)

smtg_target_add_plugin_resources (Livecut
	OUTPUT_SUBDIRECTORY
		fonts
    RESOURCES
        resource/Exo2-Regular.ttf
        resource/Exo2-Bold.ttf
)

target_link_libraries(Livecut
    PRIVATE
        sdk
        lcdsp
)

if(SMTG_MAC)
	smtg_target_setup_universal_binary(lcdsp)
	smtg_target_setup_universal_binary(Livecut)

    smtg_target_set_bundle(Livecut
        BUNDLE_IDENTIFIER com.smartelectronix.mdsp.Livecut
        INFOPLIST "${CMAKE_CURRENT_LIST_DIR}/resource/Info.plist" PREPROCESS
    )
    smtg_target_set_debug_executable(Livecut
        "/Applications/VST3PluginTestHost.app"
        "--pluginfolder;$(BUILT_PRODUCTS_DIR)"
    )
elseif(SMTG_WIN)
    target_sources(Livecut PRIVATE 
        resource/win32resource.rc
    )
    if(MSVC)
        set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT Livecut)

        smtg_target_set_debug_executable(Livecut
            "$(ProgramW6432)/Steinberg/VST3PluginTestHost/VST3PluginTestHost.exe"
            "--pluginfolder \"$(OutDir)/\""
        )
    endif()
endif(SMTG_MAC)

enable_testing()
add_executable(bbcutter_test ../tests/bbcutter_test.cpp)
target_include_directories(bbcutter_test PRIVATE ../lib)
target_link_libraries(bbcutter_test PRIVATE lcdsp)
target_compile_features(bbcutter_test PRIVATE cxx_std_17)
add_test(NAME bbcutter COMMAND bbcutter_test)

add_executable(kernel_test ../tests/kernel_test.cpp)
target_include_directories(kernel_test PRIVATE source)
target_link_libraries(kernel_test PRIVATE lcdsp sdk)
target_compile_features(kernel_test PRIVATE cxx_std_17)
add_test(NAME kernel COMMAND kernel_test)

add_executable(plugin_test ../tests/plugin_test.cpp source/processor.cpp source/parameter.cpp
    source/controller.cpp source/editordelegate.cpp source/entry.cpp
    ${vst3sdk_SOURCE_DIR}/public.sdk/source/common/memorystream.cpp
    ${vst3sdk_SOURCE_DIR}/public.sdk/source/vst/hosting/parameterchanges.cpp
    ${vst3sdk_SOURCE_DIR}/public.sdk/source/vst/hosting/hostclasses.cpp
    ${vst3sdk_SOURCE_DIR}/public.sdk/source/vst/hosting/pluginterfacesupport.cpp)
target_include_directories(plugin_test PRIVATE source)
target_link_libraries(plugin_test PRIVATE lcdsp sdk)
if(SMTG_ADD_VSTGUI)
    # compile the real editor delegate (not the stub) so GUI code is at least build-checked
    target_compile_definitions(plugin_test PRIVATE LIVECUT_VSTGUI_SUPPORT)
    # sdk again after vstgui_support: single-pass linkers need a rescan for the
    # moduleinit/pluginfactory symbols that vstguieditor.o references
    target_link_libraries(plugin_test PRIVATE vstgui_support sdk)
endif()
if(APPLE)
    target_link_libraries(plugin_test PRIVATE "-framework CoreFoundation")
endif()
target_compile_features(plugin_test PRIVATE cxx_std_17)
add_test(NAME plugin COMMAND plugin_test)
