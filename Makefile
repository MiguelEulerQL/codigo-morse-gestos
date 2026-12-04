# Projeto Codigo Morse por Gestos (MediaPipe Hands + OpenCV)
# Requer OpenCV 4 ou 5 (pkg-config opencv4/opencv5).
# Linux (Fedora): sudo dnf install opencv-devel gcc-c++
# Linux (Ubuntu): sudo apt install libopencv-dev build-essential
# macOS (Homebrew): brew install opencv
# Windows: use o CMake (veja o README)

CXX      ?= g++
PKG_CONFIG ?= pkg-config
CXXFLAGS ?= -O2
CXXFLAGS += -std=c++17 -Wall -Wextra
LDFLAGS  ?=

# Detecta OpenCV 4 ou 5 (pkg-config).
OPENCV_PKG := $(shell $(PKG_CONFIG) --exists opencv4 && echo opencv4 || echo opencv5)
CV_CFLAGS  := $(shell $(PKG_CONFIG) --cflags $(OPENCV_PKG) 2>/dev/null)
CV_LIBS    := $(shell $(PKG_CONFIG) --libs   $(OPENCV_PKG) 2>/dev/null)

SRC := $(wildcard src/*.cpp)
OBJ := $(patsubst src/%.cpp,build/%.o,$(SRC))

all: bin/morse bin/teste_decoder

build/%.o: src/%.cpp | build
	$(CXX) $(CXXFLAGS) -MMD -MP -I src $(CV_CFLAGS) -c $< -o $@

build/teste_decoder.o: tests/teste_decoder.cpp | build
	$(CXX) $(CXXFLAGS) -MMD -MP -I src -c $< -o $@

bin/assets/.pronto: $(wildcard assets/*.png assets/letras/*.png assets/models/*.onnx) | bin
	mkdir -p bin/assets
	cp -R assets/. bin/assets/
	touch $@

bin/morse: $(OBJ) | bin/assets/.pronto
	$(CXX) $(CXXFLAGS) $^ $(CV_LIBS) $(LDFLAGS) -o $@

bin/teste_decoder: build/MorseDecoder.o build/WavGenerator.o build/Estatisticas.o build/teste_decoder.o | bin
	$(CXX) $(CXXFLAGS) $^ $(LDFLAGS) -o $@

build:
	mkdir -p build

bin:
	mkdir -p bin

run: bin/morse
	./bin/morse

test: bin/teste_decoder
	./bin/teste_decoder

clean:
	rm -rf build bin

-include $(OBJ:.o=.d) build/teste_decoder.d

.PHONY: all run test clean
