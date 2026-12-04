// Carrega as cartas das letras (imagens PNG transparentes) e fornece o
// código Morse de cada letra.
#pragma once

#include <opencv2/opencv.hpp>
#include <map>
#include <string>

class LetterCards {
public:
    // Carrega o diretório de assets (procura assets/letras/letra_A.png ...).
    bool carregar(const std::string& dirAssets);

    bool tem() const;

    // Imagem RGBA da carta da letra (vazia se não encontrada).
    cv::Mat carta(char c) const;

    // Código Morse da letra (ex.: 'A' -> ".-").
    std::string codigo(char c) const;

    // Tenta descobrir o diretório de assets (cwd e relativo ao executável).
    static std::string diretorioPadrao();

private:
    std::string dir_;
    mutable std::map<char, cv::Mat> cache_;
};
