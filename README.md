# Código Morse por Gestos

Reconhecedor de código Morse por gestos da mão, em C++ com OpenCV e MediaPipe
Hands.

Fechar a mão rapidamente gera um ponto (`.`); segurar gera um traço (`-`). O
programa mostra a letra alvo (com seu código Morse); ao acertar, a tela fica
verde, toca um som e a pontuação aumenta.

![Diagrama de classes](UML/diagrama_classes.png)

## Requisitos

- OpenCV com suporte aos modelos ONNX incluídos (verificado em 4.13 e 5.1 no Linux). Módulos necessários: core, imgproc, dnn, videoio, imgcodecs e highgui
- Compilador C++17 (g++, clang ou MSVC)
- CMake 3.16+ (recomendado), ou `make` no Linux/macOS
- Som opcional. No Windows o jogo usa o áudio do sistema, no macOS usa `afplay` e no Linux procura `aplay`, `paplay` ou `ffplay` no PATH.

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

Instale o Visual Studio 2022 com a carga **Desenvolvimento para desktop com C++**.
Extraia o [OpenCV 4.12 para Windows x64](https://github.com/opencv/opencv/releases/tag/4.12.0).
Ajuste a primeira linha para a pasta que contém `build` e execute no PowerShell:

```powershell
$opencv = "C:/opencv"
$env:Path = "$opencv/build/x64/vc16/bin;$env:Path"
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 "-DOpenCV_DIR=$opencv/build/x64/vc16/lib"
cmake --build build --config Release
.\build\Release\morse.exe --diagnostico
.\build\Release\morse.exe
```

O executável precisa da pasta `assets/` que a compilação coloca ao lado dele.
Ao mover o jogo, leve essa pasta junto. As bibliotecas dinâmicas do OpenCV
também devem estar instaladas e acessíveis à aplicação.

No Linux/macOS, `./build/morse --diagnostico` verifica se os modelos ONNX
abrem e se as imagens principais estão acessíveis, sem usar a câmera.
Se o OpenCV da distribuição for antigo demais para importar os modelos,
uma alternativa é instalar `libopencv=4.12` em um ambiente conda-forge
e configurar uma nova pasta de compilação com
`cmake -S . -B build-conda -DCMAKE_PREFIX_PATH="$CONDA_PREFIX"` no ambiente ativo.
O jogo também permite indicar os recursos por `--assets <diretório>`.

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
./morse --teclado    # jogar sem abrir a câmera
./morse --no-sound
./morse --debug
```

### Menu

Clique em uma opção, use o número correspondente ou navegue com `W` e `S` e confirme com `Enter`.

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
salvas em `estatisticas.txt`, junto com o recorde em `record.txt`, na pasta de onde você iniciou o jogo. Use uma pasta com permissão de escrita.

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
3. Conta os dedos estendidos: 3 ou 4 dos dedos avaliados = mão aberta; dedos dobrados = punho.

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
