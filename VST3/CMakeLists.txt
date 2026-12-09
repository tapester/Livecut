cmake_minimum_required(VERSION 3.14.0)

set(CMAKE_OSX_DEPLOYMENT_TARGET 10.14 CACHE STRING "")

set(vst3sdk_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../vst3sdk"
    CACHE PATH "Path to the VST3 SDK source tree")

if(NOT EXISTS "${vst3sdk_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR
        "VST3 SDK not found at '${vst3sdk_SOURCE_DIR}'. "
        "Set -Dvst3sdk_SOURCE_DIR=<path-to-vst3sdk>.")
endif()

project(Livecut VERSION 1.0.0)

set(SMTG_ADD_VSTGUI ON)

set(SMTG_VSTGUI_ROOT "${vst3sdk_SOURCE_DIR}")
set(SMTG_ENABLE_VST3_HOSTING_EXAMPLES 0)
set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES 0)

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
	../lib/FirstOrderLowpass.cpp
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
            "resource/livecut_bg.png" "resource/livecut_bg_2.0x.png"
            "resource/livecut_knob.png" "resource/livecut_knob_2.0x.png"
            "resource/livecut_switch.png" "resource/livecut_switch_2.0x.png"
            "resource/livecut_cutproc11.png" "resource/livecut_cutproc11_2.0x.png"
            "resource/livecut_warpcut.png" "resource/livecut_warpcut_2.0x.png"
            "resource/livecut_sqpusher.png" "resource/livecut_sqpusher_2.0x.png"
            "resource/livecut_beataccent.png" "resource/livecut_beataccent_2.0x.png"
            "resource/livecut_motif.png" "resource/livecut_motif_2.0x.png"
            "resource/livecut_call.png" "resource/livecut_call_2.0x.png"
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
        resource/Symbola.ttf
        resource/Michroma.ttf
)

target_link_libraries(Livecut
    PRIVATE
        sdk
        lcdsp
)

if(SMTG_MAC)
	smtg_target_setup_universal_binary(lcdsp)
	smtg_target_setup_universal_binary(Livecut)

    set(CMAKE_OSX_DEPLOYMENT_TARGET 10.14)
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
    ${vst3sdk_SOURCE_DIR}/public.sdk/source/common/memorystream.cpp)
target_include_directories(plugin_test PRIVATE source)
target_link_libraries(plugin_test PRIVATE lcdsp sdk)
target_compile_features(plugin_test PRIVATE cxx_std_17)
add_test(NAME plugin COMMAND plugin_test)
