cmake_minimum_required(VERSION 3.16)
project(codigo_morse LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de compilação" FORCE)
endif()

find_package(OpenCV REQUIRED COMPONENTS core imgproc dnn videoio imgcodecs highgui)

add_executable(morse
    src/main.cpp src/Game.cpp src/HandDetector.cpp src/MorseDecoder.cpp
    src/WavGenerator.cpp src/SoundPlayer.cpp src/RecordManager.cpp
    src/LetterCards.cpp src/CoinRain.cpp src/Estatisticas.cpp
)
target_include_directories(morse PRIVATE src ${OpenCV_INCLUDE_DIRS})
target_link_libraries(morse PRIVATE ${OpenCV_LIBS})
if(WIN32)
    target_link_libraries(morse PRIVATE winmm)
endif()

add_custom_command(TARGET morse POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:morse>/assets"
    VERBATIM)

include(CTest)
if(BUILD_TESTING)
    add_executable(teste_decoder tests/teste_decoder.cpp
        src/MorseDecoder.cpp src/WavGenerator.cpp src/Estatisticas.cpp)
    target_include_directories(teste_decoder PRIVATE src)
    add_test(NAME teste_decoder COMMAND teste_decoder)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/testes/recursos/execucao")
    add_test(NAME recursos_do_jogo COMMAND morse --diagnostico)
    set_tests_properties(recursos_do_jogo PROPERTIES
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/testes/recursos/execucao")
endif()
