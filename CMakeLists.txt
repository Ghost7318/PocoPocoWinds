cmake_minimum_required(VERSION 3.22)
project(PocoPocoWinds VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---- JUCE の取得 ------------------------------------------------------------
# ローカルに third_party/JUCE があればそれを使い、無ければ自動取得します。
include(FetchContent)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/JUCE/CMakeLists.txt")
    add_subdirectory(third_party/JUCE)
else()
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(juce)
endif()

# ---- プラグイン --------------------------------------------------------------
# COMPANY_NAME "Rei" は DAW が参照する内部メタデータ専用です。
# プラグイン画面（PluginEditor）にはメーカー名を一切表示しません。
juce_add_plugin(PocoPocoWinds
    COMPANY_NAME            "Rei"
    COMPANY_COPYRIGHT       "Rei"
    BUNDLE_ID               com.rei.pocopocowinds
    PLUGIN_MANUFACTURER_CODE Rei1
    PLUGIN_CODE             Poco
    FORMATS                 VST3 Standalone
    PRODUCT_NAME            "PocoPoco Winds"
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        TRUE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES         Instrument
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_generate_juce_header(PocoPocoWinds)

target_sources(PocoPocoWinds PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/LibraryLoader.cpp)

target_compile_definitions(PocoPocoWinds PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(PocoPocoWinds PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# ---- コアロジック単体テスト（JUCE不要） --------------------------------------
add_executable(PocoCoreTest tests/CoreTest.cpp)
target_include_directories(PocoCoreTest PRIVATE Source)
enable_testing()
add_test(NAME PocoCoreTest COMMAND PocoCoreTest)
