// Gerencia o recorde salvo em arquivo (persistencia entre execucoes).
#pragma once

#include <string>

class RecordManager {
public:
    explicit RecordManager(const std::string& caminho = "record.txt");

    int recorde() const;
    bool arquivoExiste() const;

    // Carrega o recorde do arquivo (se existir).
    bool carregar();

    // Salva o recorde no arquivo.
    bool salvar(int recorde);

    std::string caminhoArquivo() const;

private:
    std::string caminho_;
    int recorde_ = 0;
    bool existe_ = false;
};
