// Testes unitarios das classes puras (MorseDecoder e WavGenerator),
// sem depender de OpenCV.
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#include "MorseDecoder.h"
#include "WavGenerator.h"

static int falhas = 0;

static void checar(bool cond, const std::string& nome) {
    std::cout << (cond ? "[OK] " : "[FALHA] ") << nome << "\n";
    if (!cond) ++falhas;
}

int main() {
    checar(MorseDecoder::decodificar(".-") == 'A', "decodificar .- = A");
    checar(MorseDecoder::decodificar("-...") == 'B', "decodificar -... = B");
    checar(MorseDecoder::decodificar("--..") == 'Z', "decodificar --.. = Z");
    checar(MorseDecoder::decodificar("-----") == '0', "decodificar ----- = 0");
    checar(MorseDecoder::decodificar("..--") == '\0', "decodificar invalido = NULO");
    checar(MorseDecoder::codigoDe('S') == "...", "codigoDe S = ...");
    checar(MorseDecoder::codigoDe('o') == "---", "codigoDe o (minusculo) = ---");
    checar(MorseDecoder::prefixoValido("."), "prefixoValido .");
    checar(MorseDecoder::prefixoValido(".-."), "prefixoValido .-.");
    checar(!MorseDecoder::prefixoValido(".-.-"), "!prefixoValido .-.-");

    MorseDecoder d;
    d.adicionarPonto();
    d.adicionarTraco();
    checar(d.bufferTexto() == ".-", "bufferTexto .-");
    checar(d.decodificarBuffer() == 'A', "decodificarBuffer A");
    d.resetar();
    checar(d.vazio(), "resetar esvazia o buffer");

    const char c = MorseDecoder::letraAleatoria();
    checar(c >= 'A' && c <= 'Z', "letraAleatoria no intervalo A-Z");

    const std::string tmp =
        (std::filesystem::temp_directory_path() / "teste_morse.wav").string();
    checar(WavGenerator::gerarTom(tmp, 440.0, 50, 0.5), "gerarTom escreve arquivo");
    std::ifstream f(tmp, std::ios::binary);
    char magic[4] = {0};
    f.read(magic, 4);
    checar(std::string(magic, 4) == "RIFF", "cabecalho WAV = RIFF");
    checar(std::filesystem::file_size(tmp) > 44, "arquivo WAV maior que o cabecalho");

    std::cout << (falhas ? "RESULTADO: FALHOU\n" : "RESULTADO: TODOS OS TESTES PASSARAM\n");
    return falhas ? 1 : 0;
}
