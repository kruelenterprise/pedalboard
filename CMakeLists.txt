cmake_minimum_required(VERSION 3.22)
project(PEDALBOARD VERSION 0.1.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Os pedais vem dos repositorios proprios, como submodulos fixos em commits conhecidos:
#   external/sustain  (kruelenterprise/sustain)   external/valoria  (kruelenterprise/valoria)   external/noisegate  (kruelenterprise/noisegate)   external/equalizer  (kruelenterprise/equalizer)   external/guitarpreamp  (kruelenterprise/guitarpreamp)   external/basspreamp  (kruelenterprise/basspreamp)   external/vocalpreamp  (kruelenterprise/vocalpreamp)
foreach(dep sustain valoria noisegate equalizer guitarpreamp basspreamp vocalpreamp chorus reverb)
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
target_include_directories(pedalboard_core INTERFACE Source external/valoria/Source external/sustain/Source external/noisegate/Source external/equalizer/Source external/equalizer/Source/EqApp external/guitarpreamp/Source external/guitarpreamp/Source/ValveApp external/basspreamp/Source external/basspreamp/Source/BassApp external/vocalpreamp/Source external/vocalpreamp/Source/VocalApp external/chorus/Source external/reverb/Source)   # valoria ANTES de sustain: os dois tem DSP/ToneStack.h
target_link_libraries(pedalboard_core INTERFACE juce::juce_audio_basics juce::juce_core juce::juce_recommended_config_flags)
target_compile_definitions(pedalboard_core INTERFACE JUCE_STANDALONE_APPLICATION=1 JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)

# Hospedagem de plugins externos (VST3 em todos os sistemas; AU no macOS) para o campo "ADICIONAR EFEITO".
add_library(pedalboard_host INTERFACE)
target_link_libraries(pedalboard_host INTERFACE pedalboard_core juce::juce_audio_processors)
target_compile_definitions(pedalboard_host INTERFACE JUCE_PLUGINHOST_VST3=1 $<$<BOOL:${APPLE}>:JUCE_PLUGINHOST_AU=1>)

enable_testing()
foreach(t board guard learntone valoria gate latency recleak)
  add_executable(test_${t} Tests/test_${t}.cpp)
  target_link_libraries(test_${t} PRIVATE pedalboard_core)
  add_test(NAME ${t} COMMAND test_${t})
endforeach()

# Plugin de teste + teste da hospedagem (desligado por padrao; liga com -DPEDALBOARD_HOST_TEST=ON)
option(PEDALBOARD_HOST_TEST "Compila o plugin de teste e o teste de hospedagem VST3" OFF)
if(PEDALBOARD_HOST_TEST)
  juce_add_plugin(TestDrive PLUGIN_MANUFACTURER_CODE Kent PLUGIN_CODE Tdrv FORMATS VST3 PRODUCT_NAME "TestDrive" COMPANY_NAME "Kruel Enterprise" IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE)
  target_sources(TestDrive PRIVATE Tests/TestPlugin/TestDrive.cpp)
  target_compile_definitions(TestDrive PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
  target_link_libraries(TestDrive PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
  add_executable(test_host Tests/test_host.cpp)
  target_link_libraries(test_host PRIVATE pedalboard_host)
  add_dependencies(test_host TestDrive_VST3)
  target_compile_definitions(test_host PRIVATE TESTPLUGIN_DIR="${CMAKE_BINARY_DIR}")
  add_test(NAME host COMMAND test_host)
  set(SUSTAIN_VST3_PATH "" CACHE PATH "Caminho do SUSTAIN.vst3 compilado (teste da hospedagem do plugin real)")
  if(SUSTAIN_VST3_PATH)
    add_executable(test_host_sustain Tests/test_host_sustain.cpp)
    target_link_libraries(test_host_sustain PRIVATE pedalboard_host)
    target_compile_definitions(test_host_sustain PRIVATE PLUG="${SUSTAIN_VST3_PATH}")
    add_test(NAME host_sustain COMMAND test_host_sustain)
  endif()
endif()

if(APPLE)
  set(_default_app ON)
else()
  set(_default_app OFF)
endif()
option(PEDALBOARD_BUILD_APP "Compila o app PEDAL BOARD" ${_default_app})
if(PEDALBOARD_BUILD_APP)
  # Imagens do app e das interfaces dos produtos (SUSTAIN e VALORIA), vindas dos submodulos. Nomes de arquivo nao colidem.
  juce_add_binary_data(pedalboard_skin SOURCES Assets/PedalboardSkin.png Assets/LibrarySkin.png Assets/Card_sustain.png Assets/Card_valoria.png Assets/Card_gate.png Assets/Card_equalizer.png Assets/Card_valve.png Assets/Card_bass.png Assets/Card_vocal.png Assets/Card_prism.png Assets/Card_aether.png external/reverb/Assets/AetherMain.png external/reverb/Assets/AetherEngines.png external/reverb/Assets/AetherAcoustic.png external/reverb/Assets/AetherConvolution.png external/chorus/Assets/PrismSkin.png external/chorus/Assets/EdLogo.png external/chorus/Assets/PrismVoices.png external/chorus/Assets/PrismModulation.png external/chorus/Assets/PrismSpectral.png external/chorus/Assets/PrismSpatial.png
    external/sustain/Assets/SustainSkin.png external/sustain/Assets/SustainCap.png external/noisegate/Assets/GateSkin.png external/equalizer/Assets/EqSkin.png external/guitarpreamp/Assets/ValveSkin.png external/guitarpreamp/Assets/CircuitSkin.png external/guitarpreamp/Assets/HarmonicsSkin.png external/guitarpreamp/Assets/AnalyzerSkin.png external/guitarpreamp/Assets/MorphSkin.png external/basspreamp/Assets/BassPreampSkin.png external/basspreamp/Assets/BassCircuitSkin.png external/basspreamp/Assets/BassHarmonicsSkin.png external/basspreamp/Assets/BassMorphSkin.png external/basspreamp/Assets/BassAnalyzerSkin.png external/vocalpreamp/Assets/VocalPreampSkin.png external/vocalpreamp/Assets/VocalCircuitSkin.png external/vocalpreamp/Assets/VocalHarmonicsSkin.png external/vocalpreamp/Assets/VocalDynamicsSkin.png external/vocalpreamp/Assets/VocalMorphSkin.png external/vocalpreamp/Assets/VocalAnalyzerSkin.png
    external/valoria/Assets/OfficialSkin.png external/valoria/Assets/ValveOff.png external/valoria/Assets/ValveHot.png external/valoria/Assets/BoostOff.png)
  juce_add_gui_app(PedalBoard
    PRODUCT_NAME "PEDAL BOARD"
    COMPANY_NAME "Kruel Enterprise"
    BUNDLE_ID com.kruelenterprise.pedalboard
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "O PEDAL BOARD precisa da entrada de audio da sua interface para processar a guitarra.")
  target_sources(PedalBoard PRIVATE Source/App/Main.cpp)
  target_compile_definitions(PedalBoard PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_MP3AUDIOFORMAT=1)
  target_link_libraries(PedalBoard PRIVATE pedalboard_host pedalboard_skin juce::juce_audio_utils juce::juce_gui_basics juce::juce_recommended_config_flags)
endif()

# Plugins (VST3 em todos os sistemas, AU no macOS, mais o app Standalone do plugin). Piloto: VALORIA.
#   cmake -B build-plugins -DPEDALBOARD_BUILD_PLUGINS=ON && cmake --build build-plugins --target ValoriaPlugin_VST3
option(PEDALBOARD_BUILD_PLUGINS "Compila os plugins VST3/AU/Standalone (piloto: VALORIA)" OFF)
if(PEDALBOARD_BUILD_PLUGINS)
  juce_add_binary_data(valoria_plugin_skin SOURCES external/valoria/Assets/OfficialSkin.png external/valoria/Assets/ValveOff.png external/valoria/Assets/ValveHot.png external/valoria/Assets/BoostOff.png)
  set(_valoria_formats VST3 Standalone)
  if(APPLE)
    list(APPEND _valoria_formats AU)
  endif()
  juce_add_plugin(ValoriaPlugin
    PRODUCT_NAME "ED AUDIO VALORIA"
    COMPANY_NAME "Kruel Enterprise"
    BUNDLE_ID com.kruelenterprise.valoria
    PLUGIN_MANUFACTURER_CODE Kent
    PLUGIN_CODE Vlra
    FORMATS ${_valoria_formats}
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Distortion
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "O VALORIA precisa da entrada de audio da sua interface para processar a guitarra.")
  target_sources(ValoriaPlugin PRIVATE Plugins/Valoria/ValoriaProcessor.cpp)
  target_include_directories(ValoriaPlugin PRIVATE Source Plugins/Valoria external/valoria/Source external/guitarpreamp/Source)
  target_compile_definitions(ValoriaPlugin PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
  # Teste: carrega o .vst3 como um host (JUCE) e confere som, automacao, estado, bypass, latencia e janela.
  add_executable(test_valoria_plugin Tests/test_valoria_plugin.cpp)
  target_link_libraries(test_valoria_plugin PRIVATE pedalboard_host)
  add_dependencies(test_valoria_plugin ValoriaPlugin_VST3)
  add_test(NAME valoria_plugin COMMAND test_valoria_plugin "$<TARGET_PROPERTY:ValoriaPlugin_VST3,JUCE_PLUGIN_ARTEFACT_FILE>")
  target_link_libraries(ValoriaPlugin PRIVATE valoria_plugin_skin juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_basics juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
