// Testes unitarios das classes puras (MorseDecoder e WavGenerator),
// sem depender de OpenCV.
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#include "Estatisticas.h"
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

    const std::string tmpStats =
        (std::filesystem::temp_directory_path() / "teste_stats.txt").string();
    {
        Estatisticas e(tmpStats);
        e.partidas = 2;
        e.letras = 10;
        e.acertos = 8;
        e.erros = 2;
        e.melhorSequencia = 5;
        e.pontosTotais = 120;
        e.tempoSeg = 75.0;
        checar(e.salvar(), "estatisticas salvar");
        checar(e.precisao() > 79.9 && e.precisao() < 80.1, "estatisticas precisao = 80%");
    }
    {
        Estatisticas e(tmpStats);
        checar(e.carregar(), "estatisticas carregar");
        checar(e.partidas == 2 && e.letras == 10 && e.acertos == 8 && e.erros == 2,
               "estatisticas valores carregados");
        checar(e.melhorSequencia == 5 && e.pontosTotais == 120,
               "estatisticas sequencia/pontos");
        checar(e.tempoSeg >= 74.0 && e.tempoSeg <= 76.0, "estatisticas tempo");
    }

    std::cout << (falhas ? "RESULTADO: FALHOU\n" : "RESULTADO: TODOS OS TESTES PASSARAM\n");
    return falhas ? 1 : 0;
}
