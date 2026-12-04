// Codigo Morse por gestos: controlador principal do jogo (estados, pontuacao,
// temporizacao dos gestos e desenho da interface).
#pragma once

#include <opencv2/opencv.hpp>
#include <chrono>
#include <string>

#include "CoinRain.h"
#include "Estatisticas.h"
#include "HandDetector.h"
#include "LetterCards.h"
#include "MorseDecoder.h"
#include "RecordManager.h"
#include "SoundPlayer.h"

class Game {
public:
    struct Config {
        int indiceCamera = 0;
        std::string video;       // caminho de um arquivo de vídeo (testes)
        std::string assetsDir;   // vazio = autodetectar
        bool semTela = false;    // headless: sem janela, salva frames em captura/
        bool usarTeclado = false;
        bool diagnostico = false;
        bool semSom = false;
        bool debug = false;
        int rodadas = 0;         // limita o nº de letras decodificadas (testes)
        int modo = 0;            // 0=menu 1=pratica 2=palavra 3=livre
        char alvo = '\0';        // força a letra alvo (testes)
    };

    explicit Game(const Config& cfg);

    // Loop principal: menu -> sessoes, ate o usuario sair.
    int rodar();

private:
    enum class Modo { MENU, PRATICA, PALAVRA, LIVRE };
    using Relogio = std::chrono::steady_clock;

    double agoraSeg() const;
    double fatorEscala() const;
    bool obterQuadro();
    void sincronizar(double inicioLoop);
    int executarMenu();
    void executarEstatisticas();
    void executarSessao(Modo modo);
    void processarGestos(const HandDetector::Info& inf, double t);

    void emitirPonto();
    void emitirTraco();
    void finalizarLetra();
    void acertar(int pontos, const std::string& msg);
    void errar(const std::string& msg);
    void proximoAlvo();
    std::string novaPalavra();

    void desenharHud(double t);
    void desenharEnvio(double t);
    void desenharMenu();
    cv::Rect linhaMenu(int opcao) const;
    static void mouseMenu(int evento, int x, int y, int flags, void* contexto);
    void desenharPainelLetra(char letra, int cx, int cy, double altura);
    void desenharSimbolos(const std::string& codigo, int cx, int cy, double escala, cv::Scalar cor);
    void desenharTextoCentral(const std::string& texto, cv::Scalar cor, int y, double escala, int espessura = 2);
    void desenharFaixa(const std::string& texto, cv::Scalar cor, int y, double escala);
    void desenharFaixaSuperior();
    void desenharStatusMao(double t);
    void log(const std::string& msg) const;

    Config cfg_;
    cv::VideoCapture cap_;
    cv::Mat quadro_;
    int selecaoMenu_ = 1;
    int cliqueMenu_ = 0;
    char cartaAtual_ = 0;
    cv::Mat cartaEscalada_;
    bool teclado_ = false;
    bool sair_ = false;

    HandDetector det_;
    MorseDecoder dec_;
    SoundPlayer som_;
    RecordManager rec_;
    Estatisticas stats_;
    LetterCards cartas_;
    CoinRain moedas_;
    cv::Mat check_;

    Modo modo_ = Modo::MENU;
    int pontos_ = 0, acertos_ = 0, erros_ = 0, sequencia_ = 0;
    char alvo_ = 'A';
    std::string palavra_;
    std::size_t indicePalavra_ = 0;
    std::string textoLivre_;

    Relogio::time_point tInicioPonto_ = Relogio::now();
    bool fechadaAntes_ = false;
    double tFechouSeg_ = 0.0;
    double tUltimoSimboloSeg_ = 0.0;
    double tUltimaLetraSeg_ = 0.0;

    double verdeAte_ = 0.0, vermelhoAte_ = 0.0, recordeAte_ = 0.0;
    std::string mensagemFlash_;

    // Feedback de envio: último símbolo e última letra (para animações).
    char simboloEnviado_ = '\0';
    double simboloEnviadoAte_ = 0.0;
    char letraConfirmada_ = '\0';
    double letraConfirmadaAte_ = 0.0;

    int cardCx_ = 0, cardCy_ = 0;
    int letrasDecodificadas_ = 0;
    int melhorSequenciaSessao_ = 0;
    double tSessaoInicioSeg_ = 0.0;
    long quadroNum_ = 0;

    static const char* JANELA;
};
