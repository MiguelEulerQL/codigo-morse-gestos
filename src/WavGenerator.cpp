#include "WavGenerator.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <filesystem>
#include <iostream>

void WavGenerator::escreverU16(std::ostream& os, unsigned short v) {
    os.put(static_cast<char>(v & 0xFF));
    os.put(static_cast<char>((v >> 8) & 0xFF));
}

void WavGenerator::escreverU32(std::ostream& os, unsigned int v) {
    os.put(static_cast<char>(v & 0xFF));
    os.put(static_cast<char>((v >> 8) & 0xFF));
    os.put(static_cast<char>((v >> 16) & 0xFF));
    os.put(static_cast<char>((v >> 24) & 0xFF));
}

bool WavGenerator::gerarTom(const std::string& caminho, double frequencia, int ms,
                            double volume, bool quadrado) {
    if (ms <= 0) ms = 1;
    const int n = static_cast<int>(AMOSTRAS_POR_SEGUNDO * ms / 1000.0);
    if (n <= 0) return false;

    std::ofstream f(std::filesystem::u8path(caminho), std::ios::binary);
    if (!f) return false;

    const int bytesDados = n * 2;

    // Cabecalho WAV padrao (RIFF / fmt / data)
    f.write("RIFF", 4);
    escreverU32(f, 36u + bytesDados);
    f.write("WAVE", 4);
    f.write("fmt ", 4);
    escreverU32(f, 16u);                    // tamanho do bloco fmt
    escreverU16(f, 1u);                     // PCM
    escreverU16(f, 1u);                     // mono
    escreverU32(f, AMOSTRAS_POR_SEGUNDO);
    escreverU32(f, AMOSTRAS_POR_SEGUNDO * 2u);  // bytes por segundo
    escreverU16(f, 2u);                     // bytes por amostra
    escreverU16(f, 16u);                    // bits por amostra
    f.write("data", 4);
    escreverU32(f, bytesDados);

    // Envelope (ataque/release) para evitar estalos.
    const int env = std::min(n / 3, AMOSTRAS_POR_SEGUNDO / 100); // ~10ms

    const double pi = 3.14159265358979323846;
    for (int i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / AMOSTRAS_POR_SEGUNDO;
        double v;
        if (quadrado) {
            v = (std::sin(2.0 * pi * frequencia * t) >= 0.0) ? 1.0 : -1.0;
            v *= 0.45; // onda quadrada soa mais forte
        } else {
            v = std::sin(2.0 * pi * frequencia * t);
        }
        double ganho = 1.0;
        if (i < env) ganho = static_cast<double>(i + 1) / env;
        if (i >= n - env) ganho = static_cast<double>(n - i) / env;
        short amostra = static_cast<short>(v * ganho * volume * 32000.0);
        escreverU16(f, static_cast<unsigned short>(amostra));
    }
    return static_cast<bool>(f);
}

bool WavGenerator::gerarMelodia(const std::string& caminho,
                                const std::vector<std::pair<double, int>>& notas,
                                double volume) {
    std::ofstream f(std::filesystem::u8path(caminho), std::ios::binary);
    if (!f) return false;

    // Calcula o tamanho total (notas + 15ms de silencio entre elas).
    int total = 0;
    for (const auto& nota : notas) {
        total += static_cast<int>(AMOSTRAS_POR_SEGUNDO * nota.second / 1000.0);
        total += static_cast<int>(AMOSTRAS_POR_SEGUNDO * 15 / 1000.0);
    }
    const int bytesDados = total * 2;

    f.write("RIFF", 4);
    escreverU32(f, 36u + bytesDados);
    f.write("WAVE", 4);
    f.write("fmt ", 4);
    escreverU32(f, 16u);
    escreverU16(f, 1u);
    escreverU16(f, 1u);
    escreverU32(f, AMOSTRAS_POR_SEGUNDO);
    escreverU32(f, AMOSTRAS_POR_SEGUNDO * 2u);
    escreverU16(f, 2u);
    escreverU16(f, 16u);
    f.write("data", 4);
    escreverU32(f, bytesDados);

    const double pi = 3.14159265358979323846;
    const auto escreverNota = [&](double freq, int ms) {
        const int n = static_cast<int>(AMOSTRAS_POR_SEGUNDO * ms / 1000.0);
        const int env = std::min(n / 3, AMOSTRAS_POR_SEGUNDO / 100);
        for (int i = 0; i < n; ++i) {
            const double t = static_cast<double>(i) / AMOSTRAS_POR_SEGUNDO;
            double v = std::sin(2.0 * pi * freq * t);
            double ganho = 1.0;
            if (i < env) ganho = static_cast<double>(i + 1) / env;
            if (i >= n - env) ganho = static_cast<double>(n - i) / env;
            short amostra = static_cast<short>(v * ganho * volume * 32000.0);
            escreverU16(f, static_cast<unsigned short>(amostra));
        }
    };
    const auto escreverSilencio = [&](int ms) {
        const int n = static_cast<int>(AMOSTRAS_POR_SEGUNDO * ms / 1000.0);
        for (int i = 0; i < n; ++i) escreverU16(f, 0u);
    };

    for (const auto& nota : notas) {
        escreverNota(nota.first, nota.second);
        escreverSilencio(15);
    }
    return static_cast<bool>(f);
}
