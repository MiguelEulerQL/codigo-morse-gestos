#include "Estatisticas.h"

#include <fstream>
#include <iostream>
#include <string>

Estatisticas::Estatisticas(const std::string& caminho) : caminho_(caminho) {}

double Estatisticas::precisao() const {
    const int total = acertos + erros;
    return total > 0 ? 100.0 * static_cast<double>(acertos) / total : 0.0;
}

std::string Estatisticas::caminhoArquivo() const { return caminho_; }

bool Estatisticas::carregar() {
    std::ifstream f(caminho_);
    if (!f) return false;

    std::string linha;
    while (std::getline(f, linha)) {
        const auto valor = [&](const std::string& chave, int& alvo) {
            const std::string p = chave + "=";
            if (linha.compare(0, p.size(), p) == 0) {
                try {
                    alvo = std::stoi(linha.substr(p.size()));
                } catch (...) {
                }
            }
        };
        valor("PARTIDAS", partidas);
        valor("LETRAS", letras);
        valor("ACERTOS", acertos);
        valor("ERROS", erros);
        valor("MELHOR_SEQUENCIA", melhorSequencia);
        valor("PONTOS", pontosTotais);
        if (linha.compare(0, 6, "TEMPO=") == 0) {
            try {
                tempoSeg = std::stod(linha.substr(6));
            } catch (...) {
            }
        }
    }
    return true;
}

bool Estatisticas::salvar() const {
    std::ofstream f(caminho_);
    if (!f) {
        std::cerr << "[MORSE] nao consegui salvar as estatisticas em " << caminho_ << "\n";
        return false;
    }
    f << "PARTIDAS=" << partidas << "\n";
    f << "LETRAS=" << letras << "\n";
    f << "ACERTOS=" << acertos << "\n";
    f << "ERROS=" << erros << "\n";
    f << "MELHOR_SEQUENCIA=" << melhorSequencia << "\n";
    f << "PONTOS=" << pontosTotais << "\n";
    f << "TEMPO=" << static_cast<long long>(tempoSeg) << "\n";
    return true;
}
