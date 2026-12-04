#include "RecordManager.h"

#include <fstream>
#include <iostream>
#include <string>

RecordManager::RecordManager(const std::string& caminho) : caminho_(caminho) {}

int RecordManager::recorde() const { return recorde_; }

bool RecordManager::arquivoExiste() const { return existe_; }

std::string RecordManager::caminhoArquivo() const { return caminho_; }

bool RecordManager::carregar() {
    std::ifstream f(caminho_);
    if (!f) {
        existe_ = false;
        recorde_ = 0;
        return false;
    }
    existe_ = true;
    std::string linha;
    while (std::getline(f, linha)) {
        const std::string prefixo = "RECORD=";
        auto pos = linha.find(prefixo);
        if (pos != std::string::npos) {
            try {
                recorde_ = std::stoi(linha.substr(pos + prefixo.size()));
            } catch (...) {
                recorde_ = 0;
            }
        }
    }
    return true;
}

bool RecordManager::salvar(int recorde) {
    std::ofstream f(caminho_);
    if (!f) {
        std::cerr << "[MORSE] nao consegui salvar o recorde em " << caminho_ << "\n";
        return false;
    }
    f << "RECORD=" << recorde << "\n";
    existe_ = true;
    recorde_ = recorde;
    return true;
}
