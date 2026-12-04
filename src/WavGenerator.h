// Gera arquivos WAV (PCM 16 bits, mono, 44,1 kHz) em C++ puro,
// sem depender de bibliotecas externas. Usado pelo SoundPlayer.
#pragma once

#include <iosfwd>
#include <string>
#include <utility>
#include <vector>

class WavGenerator {
public:
    // Escreve um tom puro (seno) ou quadrado de duracao "ms" milissegundos.
    static bool gerarTom(const std::string& caminho, double frequencia, int ms,
                         double volume = 0.6, bool quadrado = false);

    // Escreve uma melodia (sequencia de notas {frequencia, duracaoMs}).
    static bool gerarMelodia(const std::string& caminho,
                             const std::vector<std::pair<double, int>>& notas,
                             double volume = 0.6);

    static constexpr int AMOSTRAS_POR_SEGUNDO = 44100;

private:
    static void escreverU16(std::ostream& os, unsigned short v);
    static void escreverU32(std::ostream& os, unsigned int v);
};
