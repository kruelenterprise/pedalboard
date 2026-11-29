cmake_minimum_required(VERSION 3.22)
project(PEDALBOARD VERSION 0.1.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Os pedais vem dos repositorios proprios, como submodulos fixos em commits conhecidos:
#   external/sustain  (kruelenterprise/sustain)   external/valoria  (kruelenterprise/valoria)
foreach(dep sustain valoria)
  if(NOT EXISTS ${CMAKE_SOURCE_DIR}/external/${dep}/Source)
    message(FATAL_ERROR "Falta external/${dep}. Rode: git submodule update --init")
  endif()
endforeach()

include(FetchContent)
FetchContent_Declare(JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 8.0.4
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# Nucleo: Board + adaptadores (o motor do VALORIA precisa do JUCE audio_basics).
# So external/valoria/Source entra no caminho de include; o SUSTAIN e incluido por caminho relativo (os dois tem DSP/ToneStack.h).
add_library(pedalboard_core INTERFACE)
target_include_directories(pedalboard_core INTERFACE Source external/valoria/Source)
target_link_libraries(pedalboard_core INTERFACE juce::juce_audio_basics juce::juce_core juce::juce_recommended_config_flags)
target_compile_definitions(pedalboard_core INTERFACE JUCE_STANDALONE_APPLICATION=1 JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)

enable_testing()
foreach(t board)
  add_executable(test_${t} Tests/test_${t}.cpp)
  target_link_libraries(test_${t} PRIVATE pedalboard_core)
  add_test(NAME ${t} COMMAND test_${t})
endforeach()

if(APPLE)
  set(_default_app ON)
else()
  set(_default_app OFF)
endif()
option(PEDALBOARD_BUILD_APP "Compila o app PEDAL BOARD" ${_default_app})
if(PEDALBOARD_BUILD_APP)
  juce_add_binary_data(pedalboard_skin SOURCES Assets/PedalboardSkin.png Assets/LibrarySkin.png)
  juce_add_gui_app(PedalBoard
    PRODUCT_NAME "PEDAL BOARD"
    COMPANY_NAME "Kruel Enterprise"
    BUNDLE_ID com.kruelenterprise.pedalboard
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "O PEDAL BOARD precisa da entrada de audio da sua interface para processar a guitarra.")
  target_sources(PedalBoard PRIVATE Source/App/Main.cpp)
  target_compile_definitions(PedalBoard PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(PedalBoard PRIVATE pedalboard_core pedalboard_skin juce::juce_audio_utils juce::juce_gui_basics juce::juce_recommended_config_flags)
endif()
