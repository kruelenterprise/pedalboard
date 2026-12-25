cmake_minimum_required(VERSION 3.22)
project(PEDALBOARD VERSION 0.5.1)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Os pedais vem dos repositorios proprios, como submodulos fixos em commits conhecidos:
#   external/sustain  (kruelenterprise/sustain)   external/valoria  (kruelenterprise/valoria)   external/noisegate  (kruelenterprise/noisegate)   external/equalizer  (kruelenterprise/equalizer)   external/guitarpreamp  (kruelenterprise/guitarpreamp)   external/basspreamp  (kruelenterprise/basspreamp)   external/vocalpreamp  (kruelenterprise/vocalpreamp)
option(PEDALBOARD_BUILTIN_EFFECTS "Embute os pedais da Kruel (submodulos external/*). OFF = so o PEDAL BOARD, efeitos entram como plugins VST3/AU" ON)
if(PEDALBOARD_BUILTIN_EFFECTS)
foreach(dep sustain valoria noisegate equalizer guitarpreamp basspreamp vocalpreamp chorus reverb delay)
  if(NOT EXISTS ${CMAKE_SOURCE_DIR}/external/${dep}/Source)
    message(FATAL_ERROR "Falta external/${dep}. Rode: git submodule update --init")
  endif()
endforeach()
if(NOT EXISTS ${CMAKE_SOURCE_DIR}/external/signature-series/valve-solo-distortion/Source)
  message(FATAL_ERROR "Falta external/signature-series. Rode: git submodule update --init")
endif()
else()
  # So o PEDAL BOARD: o nucleo ainda usa o gravador do repositorio chorus (Prism/PrismRecorder.h).
  if(NOT EXISTS ${CMAKE_SOURCE_DIR}/external/chorus/Source)
    message(FATAL_ERROR "Falta external/chorus. Rode: git submodule update --init external/chorus")
  endif()
endif()

include(FetchContent)
FetchContent_Declare(JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 8.0.4
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# Nucleo: Board + adaptadores (o motor do VALORIA precisa do JUCE audio_basics).
# So external/valoria/Source entra no caminho de include; o SUSTAIN e incluido por caminho relativo (os dois tem DSP/ToneStack.h).
add_library(pedalboard_core INTERFACE)
target_include_directories(pedalboard_core INTERFACE Source external/valoria/Source external/sustain/Source external/noisegate/Source external/equalizer/Source external/equalizer/Source/EqApp external/guitarpreamp/Source external/guitarpreamp/Source/ValveApp external/basspreamp/Source external/basspreamp/Source/BassApp external/vocalpreamp/Source external/vocalpreamp/Source/VocalApp external/chorus/Source external/reverb/Source external/delay/Source external/signature-series/valve-solo-distortion vendor)   # valoria ANTES de sustain: os dois tem DSP/ToneStack.h
target_link_libraries(pedalboard_core INTERFACE juce::juce_audio_basics juce::juce_core juce::juce_dsp juce::juce_recommended_config_flags)
# VALVE SOLO DISTORTION (Signature Series): nucleo DSP do submodulo (1 .cpp, independente de JUCE)
if(PEDALBOARD_BUILTIN_EFFECTS)
  add_library(vsd_core STATIC external/signature-series/valve-solo-distortion/Source/DSP/ValveSoloProcessor.cpp)
  target_include_directories(vsd_core PRIVATE external/signature-series/valve-solo-distortion/Source external/signature-series/valve-solo-distortion/Source/DSP)
  target_link_libraries(pedalboard_core INTERFACE vsd_core)
endif()
target_compile_definitions(pedalboard_core INTERFACE PB_BUILTIN_EFFECTS=$<BOOL:${PEDALBOARD_BUILTIN_EFFECTS}> JUCE_STANDALONE_APPLICATION=1 JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0 _USE_MATH_DEFINES PRISM_LICENSE_PUBKEY_HEX="" PRISM_PRODUCT_SLUG="chorus" PRISM_LICENSE_SERVER="")
# Licenca do PRISM (embutido no app sem chave publica = sem cobranca aqui; so precisa linkar).
set(_ED external/chorus/Source/EdLicense)
add_library(edlicense_embedded STATIC ${_ED}/EdLicense.cpp ${_ED}/third_party/ed25519/fe.c ${_ED}/third_party/ed25519/ge.c ${_ED}/third_party/ed25519/sc.c ${_ED}/third_party/ed25519/sha512.c ${_ED}/third_party/ed25519/verify.c)
target_include_directories(edlicense_embedded PUBLIC external/chorus/Source)
target_link_libraries(pedalboard_core INTERFACE edlicense_embedded)

# Hospedagem de plugins externos (VST3 em todos os sistemas; AU no macOS) para o campo "ADICIONAR EFEITO".
add_library(pedalboard_host INTERFACE)
target_link_libraries(pedalboard_host INTERFACE pedalboard_core juce::juce_audio_processors)
target_compile_definitions(pedalboard_host INTERFACE JUCE_PLUGINHOST_VST3=1 $<$<BOOL:${APPLE}>:JUCE_PLUGINHOST_AU=1>)

enable_testing()
if(PEDALBOARD_BUILTIN_EFFECTS)
foreach(t board guard learntone valoria gate latency recleak chronos_pedal i18n signature)
  add_executable(test_${t} Tests/test_${t}.cpp)
  target_link_libraries(test_${t} PRIVATE pedalboard_core)
  add_test(NAME ${t} COMMAND test_${t})
endforeach()
endif()

# Loja dentro do app (resumo assinado, catalogo, badges): nao depende dos efeitos embutidos
add_executable(test_store Tests/test_store.cpp)
target_link_libraries(test_store PRIVATE pedalboard_core)
add_test(NAME store COMMAND test_store)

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
  if(PEDALBOARD_BUILTIN_EFFECTS)
    juce_add_binary_data(pedalboard_skin SOURCES Assets/BronzeInterface.png Assets/PedalboardSkin.png Assets/LibrarySkin.png Assets/Card_sustain.png Assets/Card_valoria.png Assets/Card_gate.png Assets/Card_equalizer.png Assets/Card_valve.png Assets/Card_bass.png Assets/Card_vocal.png Assets/Card_prism.png Assets/Card_aether.png Assets/Card_chronos.png external/reverb/Assets/AetherMain.png external/reverb/Assets/AetherEngines.png external/reverb/Assets/AetherAcoustic.png external/reverb/Assets/AetherConvolution.png external/chorus/Assets/PrismSkin.png external/chorus/Assets/EdLogo.png external/chorus/Assets/PrismVoices.png external/chorus/Assets/PrismModulation.png external/chorus/Assets/PrismSpectral.png external/chorus/Assets/PrismSpatial.png external/delay/Assets/skins/chronos_0.jpg external/delay/Assets/skins/chronos_1.jpg external/delay/Assets/skins/chronos_2.jpg external/delay/Assets/skins/chronos_3.jpg external/delay/Assets/skins/chronos_4.jpg external/delay/Assets/skins/chronos_5.jpg external/delay/Assets/skins/chronos_6.jpg external/delay/Assets/skins/chronos_7.jpg
    external/sustain/Assets/SustainSkin.png external/sustain/Assets/SustainCap.png external/noisegate/Assets/GateSkin.png external/equalizer/Assets/EqSkin.png external/guitarpreamp/Assets/ValveSkin.png external/guitarpreamp/Assets/CircuitSkin.png external/guitarpreamp/Assets/HarmonicsSkin.png external/guitarpreamp/Assets/AnalyzerSkin.png external/guitarpreamp/Assets/MorphSkin.png external/basspreamp/Assets/BassPreampSkin.png external/basspreamp/Assets/BassCircuitSkin.png external/basspreamp/Assets/BassHarmonicsSkin.png external/basspreamp/Assets/BassMorphSkin.png external/basspreamp/Assets/BassAnalyzerSkin.png external/vocalpreamp/Assets/VocalPreampSkin.png external/vocalpreamp/Assets/VocalCircuitSkin.png external/vocalpreamp/Assets/VocalHarmonicsSkin.png external/vocalpreamp/Assets/VocalDynamicsSkin.png external/vocalpreamp/Assets/VocalMorphSkin.png external/vocalpreamp/Assets/VocalAnalyzerSkin.png
    external/valoria/Assets/OfficialSkin.png external/valoria/Assets/ValveOff.png external/valoria/Assets/ValveHot.png external/valoria/Assets/BoostOff.png)
  else()
    juce_add_binary_data(pedalboard_skin SOURCES Assets/BronzeInterface.png Assets/PedalboardSkin.png Assets/LibrarySkin.png)
  endif()
  juce_add_gui_app(PedalBoard
    PRODUCT_NAME "ED Pedal Board"
    ICON_BIG "${CMAKE_SOURCE_DIR}/Assets/PedalBoard_icon.png"
    COMPANY_NAME "Kruel Enterprise"
    BUNDLE_ID com.kruelenterprise.pedalboard
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "O PEDAL BOARD precisa da entrada de audio da sua interface para processar a guitarra.")
  target_sources(PedalBoard PRIVATE Source/App/Main.cpp)
  target_compile_definitions(PedalBoard PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_MP3AUDIOFORMAT=1)
  # Edicao da LOJA: efeitos travados ate a compra, conta ED AUDIO e badges (Source/Store). Build local do dono: OFF (tudo liberado).
  option(PEDALBOARD_STORE "Edicao da loja: efeitos embutidos travados ate a compra" OFF)
  set(PEDALBOARD_STORE_PUBKEY_HEX "" CACHE STRING "Chave publica Ed25519 da loja (hex); vazia = busca na 1a conexao")
  if(PEDALBOARD_STORE)
    target_compile_definitions(PedalBoard PRIVATE PB_STORE=1 PB_STORE_PUBKEY_HEX="${PEDALBOARD_STORE_PUBKEY_HEX}")
  endif()
  target_link_libraries(PedalBoard PRIVATE pedalboard_host pedalboard_skin juce::juce_audio_utils juce::juce_gui_basics juce::juce_recommended_config_flags)
endif()
