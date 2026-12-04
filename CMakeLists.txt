cmake_minimum_required(VERSION 3.16)
project(codigo_morse LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(OpenCV REQUIRED)

add_executable(morse
    src/main.cpp
    src/Game.cpp
    src/HandDetector.cpp
    src/MorseDecoder.cpp
    src/WavGenerator.cpp
    src/SoundPlayer.cpp
    src/RecordManager.cpp
    src/LetterCards.cpp
    src/CoinRain.cpp
    src/Estatisticas.cpp
)
target_include_directories(morse PRIVATE src)
target_link_libraries(morse PRIVATE ${OpenCV_LIBS})

# Copia os assets (imagens + modelos ONNX) para junto do executável, para que
# o jogo encontre-os independentemente do diretório de trabalho.
add_custom_command(TARGET morse POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:morse>/assets)

# Teste unitário das classes puras (não precisa de OpenCV).
add_executable(teste_decoder
    tests/teste_decoder.cpp
    src/MorseDecoder.cpp
    src/WavGenerator.cpp
    src/Estatisticas.cpp
)
target_include_directories(teste_decoder PRIVATE src)

enable_testing()
add_test(NAME teste_decoder COMMAND teste_decoder)
