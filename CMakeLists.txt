cmake_minimum_required(VERSION 3.22)
project(Livecut VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET 10.13 CACHE STRING "")

include(FetchContent)
FetchContent_Declare(JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 8.0.15
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(formats VST3 Standalone)
if(APPLE)
  list(APPEND formats AU)
endif()

juce_add_plugin(Livecut
  COMPANY_NAME "Smartelectronix"
  BUNDLE_ID com.smartelectronix.mdsp.Livecut
  PLUGIN_MANUFACTURER_CODE MDSP
  PLUGIN_CODE lvct
  FORMATS ${formats}
  PRODUCT_NAME "Livecut")

juce_generate_juce_header(Livecut)

target_sources(Livecut PRIVATE
  Source/BBCutter.cpp
  Source/BitCrusher.cpp
  Source/Comb.cpp
  Source/Control.cpp
  Source/DelayLine.cpp
  Source/FirstOrderLowpass.cpp
  Source/LivecutEditor.cpp
  Source/LivecutLookAndFeel.cpp
  Source/LivecutProcessor.cpp
  Source/ParamButton.cpp
  Source/ParamLabel.cpp
  Source/ParamSlider.cpp
  Source/Params.cpp
  Source/SQPAmp.cpp)

target_compile_definitions(Livecut PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  # shortcut: re-enables bind1st/mem_fun, removed in C++17; replace with lambdas if a compiler drops these switches
  _LIBCPP_ENABLE_CXX17_REMOVED_BINDERS
  _LIBCPP_ENABLE_CXX17_REMOVED_UNARY_BINARY_FUNCTION
  _HAS_AUTO_PTR_ETC=1)

target_link_libraries(Livecut
  PRIVATE juce::juce_audio_utils
  PUBLIC juce::juce_recommended_config_flags)

enable_testing()
add_executable(bbcutter_test tests/bbcutter_test.cpp Source/BBCutter.cpp)
target_include_directories(bbcutter_test PRIVATE Source)
add_test(NAME bbcutter COMMAND bbcutter_test)
