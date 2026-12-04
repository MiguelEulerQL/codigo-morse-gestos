// Estatisticas do jogador, persistidas em arquivo entre as execucoes.
#pragma once

#include <string>

class Estatisticas {
public:
    explicit Estatisticas(const std::string& caminho = "estatisticas.txt");

    bool carregar();
    bool salvar() const;

    // Precisao (acertos sobre o total) em porcentagem.
    double precisao() const;

    std::string caminhoArquivo() const;

    int partidas = 0;         // sessoes jogadas
    int letras = 0;           // letras decodificadas
    int acertos = 0;
    int erros = 0;
    int melhorSequencia = 0;  // maior sequencia de acertos
    int pontosTotais = 0;     // soma dos pontos de todas as partidas
    double tempoSeg = 0.0;    // tempo total jogado

private:
    std::string caminho_;
};
