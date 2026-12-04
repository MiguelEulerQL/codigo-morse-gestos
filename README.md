# Código Morse por Gestos

Reconhecedor de código Morse por gestos da mão, em C++ com OpenCV e MediaPipe
Hands.

Fechar a mão rapidamente gera um ponto (`.`); segurar gera um traço (`-`). O
programa mostra a letra alvo (com seu código Morse); ao acertar, a tela fica
verde, toca um som e a pontuação aumenta.

![Diagrama de classes](UML/diagrama_classes.png)

## Requisitos

- OpenCV 4 ou 5 (módulos core, imgproc, dnn, videoio, imgcodecs, highgui)
- Compilador C++17 (g++, clang ou MSVC)
- CMake 3.16+ (recomendado), ou `make` no Linux/macOS
- Som (opcional): `aplay`, `paplay` ou `ffplay` no PATH

## Como compilar

### Linux

```bash
# Fedora
sudo dnf install opencv-devel gcc-c++ cmake
# Ubuntu/Debian
sudo apt install libopencv-dev build-essential cmake

cmake -B build -S .
cmake --build build
./build/morse
```

### macOS

```bash
brew install opencv cmake
cmake -B build -S .
cmake --build build
./build/morse
```

### Windows

Instale o OpenCV (via vcpkg ou o instalador oficial) e o Visual Studio:

```powershell
cmake -B build -S .
cmake --build build --config Release
.\build\Release\morse.exe
```

O CMake copia a pasta `assets/` para junto do executável automaticamente, então
o jogo encontra as imagens e os modelos sem depender do diretório de trabalho.

Alternativa no Linux/macOS, com `make`:

```bash
make
./bin/morse
```

## Como usar

```bash
./morse          # abre o menu
./morse --pratica
./morse --palavra
./morse --livre
./morse --no-sound
./morse --debug
```

### Menu

| Tecla | Modo |
|-------|------|
| `1` | Praticar letra |
| `2` | Soletrar palavra |
| `3` | Rádio Morse (livre) |
| `4` | Estatísticas |
| `5` / `ESC` | Sair |

### Estatísticas

O menu `4` mostra as estatísticas acumuladas (partidas, letras decodificadas,
acertos, erros, precisão, melhor sequência, pontos e tempo jogado). Elas ficam
salvas em `estatisticas.txt`, junto com o recorde em `record.txt`.

### Controles

| Ação | Gesto / tecla |
|------|---------------|
| Ponto | Fechar a mão rapidamente (ou `.`) |
| Traço | Fechar e segurar (ou `-`) |
| Confirmar letra | Pausa com a mão aberta (ou `espaço`) |
| Menu / sair | `ESC` / `q` |

Sem câmera, o jogo entra automaticamente em modo teclado.

## Detecção da mão

Usa o MediaPipe Hands (modelos ONNX incluídos em `assets/models/`), via
`cv::dnn`:

1. O detector de palma localiza a mão no quadro.
2. O estimador de pose devolve os 21 pontos da mão.
3. Conta os dedos estendidos: 4 dedos = mão aberta; dedos dobrados = punho.

## Testes

```bash
make test                 # ou: ctest --test-dir build
```

## Estrutura

```
assets/     imagens e modelos ONNX
src/        código-fonte C++
tests/      teste unitário do decodificador
tools/      diagnóstico do detector de mão
UML/        diagrama de classes
```

## Atribuição

Os modelos de detecção de mão são do MediaPipe (Google), distribuídos pelo
OpenCV Zoo, sob licença Apache 2.0. Veja `THIRD_PARTY_NOTICES.md`.
