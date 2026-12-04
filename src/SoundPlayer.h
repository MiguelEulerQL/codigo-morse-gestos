// Toca os sons do jogo. Os arquivos WAV sao gerados em tempo de execucao
// pelo WavGenerator e reproduzidos pelo sistema ou por um player disponível.
#pragma once

#include <string>

class SoundPlayer {
public:
    SoundPlayer();
    explicit SoundPlayer(bool habilitado);

    bool disponivel() const;

    void tocarPonto();
    void tocarTraco();
    void tocarAcerto();
    void tocarErro();
    void tocarRecorde();

private:
    void garantirArquivos();
    void tocarArquivo(const std::string& caminho);
    static std::string detectarPlayer();

    bool habilitado_;
    std::string comando_;  // ex.: "aplay -q"
    std::string dir_;
    std::string ponto_, traco_, acerto_, erro_, recorde_;
};
