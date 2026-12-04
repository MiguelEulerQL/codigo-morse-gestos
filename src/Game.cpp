#include "Game.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <iostream>
#include <thread>

#include "Overlay.h"
#include "Imagem.h"

const char* Game::JANELA = "Codigo Morse";

namespace {
const double PONTO_MAXIMO_MS = 350.0;  // fechada <= 350 ms -> ponto, senao traco
const double FECHADO_MINIMO_MS = 70.0; // ignora "cliques" muito curtos
const double GAP_LETRA_MS = 950.0;     // pausa para concluir a letra
const double GAP_PALAVRA_MS = 2100.0;  // pausa = espaco entre palavras
const int PONTOS_LETRA = 10;
const int PONTOS_PALAVRA = 25;
const int PONTOS_LIVRE = 5;
const int PONTOS_SEQUENCIA = 5;  // bonus por sequencia de acertos
const char* PALAVRAS[] = {"SOS", "OLA", "MORSE", "CASA", "CODIGO", "JAVA", "CPP", "FLUXO"};
const int NUM_PALAVRAS = static_cast<int>(sizeof(PALAVRAS) / sizeof(PALAVRAS[0]));

// Escurece uma cor proporcionalmente (efeito de fade).
cv::Scalar fade(cv::Scalar c, double a) {
    return cv::Scalar(c[0] * a, c[1] * a, c[2] * a);
}

// Desenha texto com contorno escuro e antialias, para ler bem sobre o vídeo.
void textoLegivel(cv::Mat& img, const std::string& txt, cv::Point p,
                  int fonte, double escala, cv::Scalar cor, int espessura) {
    if (txt.empty() || img.empty()) return;
    const int contorno = espessura + std::max(2, static_cast<int>(2.0 * escala));
    cv::putText(img, txt, p, fonte, escala, cv::Scalar(8, 8, 14), contorno, cv::LINE_AA);
    cv::putText(img, txt, p, fonte, escala, cor, espessura, cv::LINE_AA);
}
}  // namespace

Game::Game(const Config& cfg) : cfg_(cfg) {
    std::srand(static_cast<unsigned>(std::time(nullptr)));
}

double Game::agoraSeg() const {
    return std::chrono::duration<double>(Relogio::now() - tInicioPonto_).count();
}

double Game::fatorEscala() const {
    if (quadro_.empty()) return 1.0;
    return std::min(quadro_.rows / 720.0, quadro_.cols / 960.0);
}

void Game::log(const std::string& msg) const {
    std::cout << "[MORSE] " << msg << "\n";
}

bool Game::obterQuadro() {
    if (!cap_.isOpened()) return false;
    if (!cap_.read(quadro_) || quadro_.empty()) {
        if (!cfg_.video.empty()) {
            // vídeo em loop para testes
            cap_.set(cv::CAP_PROP_POS_FRAMES, 0);
            return cap_.read(quadro_) && !quadro_.empty();
        }
        return false;
    }
    return true;
}

void Game::sincronizar(double inicioLoop) {
    // A câmera já entrega os quadros em tempo real; para arquivos de vídeo
    // precisamos segurar o ritmo para os tempos de ponto/traço valerem.
    if (cfg_.video.empty()) return;
    double fps = cap_.get(cv::CAP_PROP_FPS);
    if (fps <= 0.0) fps = 30.0;
    const double resto = (1.0 / fps) - (agoraSeg() - inicioLoop);
    if (resto > 0.0) {
        std::this_thread::sleep_for(
            std::chrono::milliseconds(static_cast<int>(resto * 1000.0)));
    }
}

int Game::rodar() {
    rec_.carregar();
    stats_.carregar();

    // Valida a configuração antes de abrir qualquer coisa.
    if (cfg_.semTela && cfg_.modo == 0) {
        std::cerr << "[MORSE] --headless precisa de um modo "
                     "(--pratica, --palavra ou --livre)\n";
        return 2;
    }

    const std::string assets = cfg_.assetsDir.empty() ? LetterCards::diretorioPadrao() : cfg_.assetsDir;
    cartas_.carregar(assets);

    if (!assets.empty()) {
        moedas_.carregar(assets + "/moeda.png");
        check_ = lerPng(std::filesystem::u8path(assets) / "check.png");
    }
    if (cfg_.diagnostico) {
        const bool modelos = det_.carregarModelos(assets);
        const bool imagens = !cartas_.carta('A').empty() && !check_.empty() && moedas_.tem();
        std::cout << "[MORSE] OpenCV " << CV_VERSION << " | assets: " << assets
                  << " | imagens: " << (imagens ? "OK" : "falha")
                  << " | modelos: " << (modelos ? "OK" : "falha") << "\n";
        return modelos && imagens ? 0 : 1;
    }
    som_ = SoundPlayer(!cfg_.semSom);
    if (cfg_.semTela) std::filesystem::create_directories("captura");

    if (!cfg_.video.empty()) {
        cap_.open(cfg_.video);
        if (!cap_.isOpened()) {
            std::cerr << "[MORSE] nao consegui abrir o video: " << cfg_.video << "\n";
            return 1;
        }
    } else if (!cfg_.usarTeclado) {
        cap_.open(cfg_.indiceCamera);
    }
    teclado_ = cfg_.usarTeclado || !cap_.isOpened();
    if (!teclado_ && !det_.carregarModelos(assets)) {
        std::cerr << "[MORSE] Modelos indisponiveis. Confira --assets ou use o teclado.\n";
        teclado_ = true;
    }
    if (teclado_ && cfg_.semTela) {
        std::cerr << "[MORSE] Modo sem tela precisa de video ou camera com modelos ativos.\n";
        return 2;
    }
    if (teclado_) log("modo teclado (. ponto, - traco, espaco confirma)");
    if (!cfg_.semTela) cv::namedWindow(JANELA, cv::WINDOW_NORMAL);

    if (cfg_.modo != 0) {
        executarSessao(static_cast<Modo>(cfg_.modo));
        return 0;
    }

    // Menu: o programa roda indefinidamente ate o usuario escolher sair.
    while (!sair_) {
        int sel = executarMenu();
        if (sel < 0) break;
        if (sel == 4) { executarEstatisticas(); continue; }
        if (sel >= 1 && sel <= 3) executarSessao(static_cast<Modo>(sel));
    }
    log("record final: " + std::to_string(rec_.recorde()) + " (arquivo " +
        rec_.caminhoArquivo() + ")");
    return 0;
}

int Game::executarMenu() {
    cliqueMenu_ = 0;
    cv::setMouseCallback(JANELA, mouseMenu, this);
    int escolha = 0;
    while (true) {
        const double inicioLoop = agoraSeg();
        if (!obterQuadro() || quadro_.empty()) {
            quadro_ = cv::Mat(540, 960, CV_8UC3, cv::Scalar(24, 26, 38));
        } else {
            cv::flip(quadro_, quadro_, 1);  // espelho
        }
        desenharMenu();
        if (!cfg_.semTela) cv::imshow(JANELA, quadro_);
        int k = cv::waitKey(cfg_.semTela ? 1 : 30) & 0xFF;
        sincronizar(inicioLoop);
        if (k == 27 || k == 'q') escolha = 5;
        else if (k >= '1' && k <= '5') escolha = k - '0';
        else if (k == 's' || k == 'S') selecaoMenu_ = selecaoMenu_ % 5 + 1;
        else if (k == 'w' || k == 'W') selecaoMenu_ = (selecaoMenu_ + 3) % 5 + 1;
        else if (k == 13 || k == 10 || k == ' ') escolha = selecaoMenu_;
        else escolha = cliqueMenu_;
        if (escolha) break;
    }
    cv::setMouseCallback(JANELA, nullptr);
    selecaoMenu_ = escolha;
    return escolha == 5 ? -1 : escolha;
}

void Game::executarEstatisticas() {
    while (!sair_) {
        if (!obterQuadro() || quadro_.empty()) {
            quadro_ = cv::Mat(540, 960, CV_8UC3, cv::Scalar(24, 26, 38));
        } else {
            cv::flip(quadro_, quadro_, 1);  // espelho
        }

        const double esc = fatorEscala();
        auto S = [esc](double v) { return static_cast<int>(v * esc); };
        retanguloTranslucido(quadro_, cv::Rect(0, 0, quadro_.cols, quadro_.rows),
                             cv::Scalar(24, 26, 38), 0.78);

        desenharTextoCentral("E S T A T I S T I C A S", cv::Scalar(120, 220, 255),
                             S(80), 1.3 * esc, std::max(2, S(3)));

        const int x0 = quadro_.cols / 2 - S(270);
        int y = S(180);
        const int passo = S(52);
        auto linha = [&](const std::string& chave, const std::string& valor,
                         const cv::Scalar& corValor) {
            textoLegivel(quadro_, chave, cv::Point(x0, y), cv::FONT_HERSHEY_SIMPLEX,
                         0.62 * esc, cv::Scalar(170, 170, 190), std::max(1, S(2)));
            const cv::Size sz = cv::getTextSize(valor, cv::FONT_HERSHEY_SIMPLEX,
                                                0.62 * esc, std::max(1, S(2)), nullptr);
            textoLegivel(quadro_, valor, cv::Point(quadro_.cols - x0 - sz.width, y),
                         cv::FONT_HERSHEY_SIMPLEX, 0.62 * esc, corValor, std::max(1, S(2)));
            y += passo;
        };

        char b[64];
        linha("Partidas:", std::to_string(stats_.partidas), cv::Scalar(255, 255, 255));
        linha("Letras decodificadas:", std::to_string(stats_.letras), cv::Scalar(255, 255, 255));
        linha("Acertos:", std::to_string(stats_.acertos), cv::Scalar(0, 255, 120));
        linha("Erros:", std::to_string(stats_.erros), cv::Scalar(0, 120, 255));
        std::snprintf(b, sizeof(b), "%.1f%%", stats_.precisao());
        linha("Precisao:", b, cv::Scalar(80, 220, 255));
        linha("Melhor sequencia:", std::to_string(stats_.melhorSequencia),
              cv::Scalar(255, 230, 120));
        linha("Pontos totais:", std::to_string(stats_.pontosTotais), cv::Scalar(255, 255, 255));
        const int seg = static_cast<int>(stats_.tempoSeg);
        std::snprintf(b, sizeof(b), "%dmin %ds", seg / 60, seg % 60);
        linha("Tempo jogado:", b, cv::Scalar(255, 255, 255));
        linha("Recorde:", std::to_string(rec_.recorde()), cv::Scalar(255, 230, 120));

        desenharTextoCentral("ESC para voltar", cv::Scalar(200, 200, 200),
                             quadro_.rows - S(26), 0.55 * esc, 1);

        if (!cfg_.semTela) cv::imshow(JANELA, quadro_);
        int k = cv::waitKey(cfg_.semTela ? 1 : 30) & 0xFF;
        if (k == 27 || k == 'q') break;
    }
}

void Game::executarSessao(Modo modo) {
    modo_ = modo;
    pontos_ = acertos_ = erros_ = sequencia_ = 0;
    letrasDecodificadas_ = 0;
    dec_.resetar();
    textoLivre_.clear();
    fechadaAntes_ = false;
    tUltimoSimboloSeg_ = tUltimaLetraSeg_ = agoraSeg();
    verdeAte_ = vermelhoAte_ = recordeAte_ = 0.0;
    mensagemFlash_.clear();
    moedas_.limpar();
    simboloEnviadoAte_ = letraConfirmadaAte_ = 0;
    cardCx_ = cardCy_ = 0;
    quadroNum_ = 0;
    tSessaoInicioSeg_ = agoraSeg();
    melhorSequenciaSessao_ = 0;
    double ultimoQuadro = tSessaoInicioSeg_;

    if (modo_ == Modo::PRATICA) proximoAlvo();
    if (modo_ == Modo::PALAVRA) { palavra_ = novaPalavra(); indicePalavra_ = 0; }

    log("sessao iniciada (modo " + std::to_string(static_cast<int>(modo_)) + ")");

    while (!sair_) {
        const double inicioLoop = agoraSeg();
        if (!obterQuadro() || quadro_.empty()) {
            if (!teclado_) break;
            quadro_ = cv::Mat(540, 960, CV_8UC3, cv::Scalar(24, 26, 38));
        }
        if (cap_.isOpened()) cv::flip(quadro_, quadro_, 1);  // MODO ESPELHO (usabilidade)

        const double t = agoraSeg();
        HandDetector::Info inf;
        if (!teclado_) inf = det_.atualizar(quadro_);
        processarGestos(inf, t);
        if (!teclado_) det_.desenharTracker(quadro_);
        moedas_.atualizar(t - ultimoQuadro);
        ultimoQuadro = t;
        desenharHud(t);
        if (cfg_.debug) det_.desenharDebug(quadro_, true);

        if (cfg_.debug && !teclado_ && quadroNum_ % 10 == 0) {
            std::cout << "[DEBUG] estado=" << static_cast<int>(inf.estado)
                      << " conf=" << inf.confianca
                      << " area%=" << inf.areaPct << "\n";
        }
        if (cfg_.semTela) {
            if (quadroNum_ % 10 == 0) {
                char nome[64];
                std::snprintf(nome, sizeof(nome), "captura/frame_%06ld.png", quadroNum_);
                cv::imwrite(nome, quadro_);
            }
        } else {
            cv::imshow(JANELA, quadro_);
        }

        int k = cfg_.semTela ? -1 : (cv::waitKey(15) & 0xFF);
        sincronizar(inicioLoop);
        if (k == 27) break;                    // ESC -> volta ao menu
        if (k == 'q') { sair_ = true; break; }
        if (k == '.') emitirPonto();
        if (k == '-') emitirTraco();
        if (k == ' ') finalizarLetra();

        ++quadroNum_;
        if (cfg_.rodadas > 0 && letrasDecodificadas_ >= cfg_.rodadas) {
            log("rodadas concluidas");
            break;
        }
    }

    // Atualiza e salva as estatisticas.
    stats_.partidas++;
    stats_.letras += letrasDecodificadas_;
    stats_.acertos += acertos_;
    stats_.erros += erros_;
    stats_.melhorSequencia = std::max(stats_.melhorSequencia, melhorSequenciaSessao_);
    stats_.pontosTotais += pontos_;
    stats_.tempoSeg += agoraSeg() - tSessaoInicioSeg_;
    stats_.salvar();

    std::cout << "[MORSE] fim da sessao: pontos=" << pontos_
              << " acertos=" << acertos_ << " erros=" << erros_
              << " record=" << rec_.recorde() << "\n";
}

void Game::processarGestos(const HandDetector::Info& inf, double t) {
    const bool fechada = inf.estado == HandDetector::Estado::FECHADA;
    const bool aberta = inf.estado == HandDetector::Estado::ABERTA;

    if (fechada && !fechadaAntes_) tFechouSeg_ = t;
    if (aberta && inf.detectou && fechadaAntes_) {
        const double dur = 1000.0 * (t - tFechouSeg_);
        if (dur >= FECHADO_MINIMO_MS) {
            if (dur <= PONTO_MAXIMO_MS) emitirPonto();
            else emitirTraco();
        }
    }
    fechadaAntes_ = fechada;

    if ((aberta && inf.detectou) || teclado_) {
        const double desde = 1000.0 * (t - tUltimoSimboloSeg_);
        if (!dec_.vazio() && desde > GAP_LETRA_MS) {
            finalizarLetra();
        } else if (dec_.vazio() && modo_ == Modo::LIVRE && !textoLivre_.empty() &&
                   textoLivre_.back() != ' ' &&
                   1000.0 * (t - tUltimaLetraSeg_) > GAP_PALAVRA_MS) {
            textoLivre_ += ' ';
            tUltimaLetraSeg_ = t;
            log("espaco entre palavras");
        }
    }
}

void Game::emitirPonto() {
    dec_.adicionarPonto();
    const double t = agoraSeg();
    tUltimoSimboloSeg_ = t;
    simboloEnviado_ = '.';
    simboloEnviadoAte_ = t + 0.45;
    som_.tocarPonto();
    if (cfg_.debug) log("ponto -> buffer [" + dec_.bufferTexto() + "]");
}

void Game::emitirTraco() {
    dec_.adicionarTraco();
    const double t = agoraSeg();
    tUltimoSimboloSeg_ = t;
    simboloEnviado_ = '-';
    simboloEnviadoAte_ = t + 0.6;
    som_.tocarTraco();
    if (cfg_.debug) log("traco -> buffer [" + dec_.bufferTexto() + "]");
}

void Game::finalizarLetra() {
    if (dec_.vazio()) return;
    const char ch = dec_.decodificarBuffer();
    dec_.resetar();
    const double t = agoraSeg();
    tUltimoSimboloSeg_ = t;
    tUltimaLetraSeg_ = t;

    if (ch == '\0') {
        errar("sinal invalido");
        return;
    }
    ++letrasDecodificadas_;
    log("letra decodificada: " + std::string(1, ch));
    letraConfirmada_ = ch;
    letraConfirmadaAte_ = t + 0.9;

    switch (modo_) {
        case Modo::PRATICA:
            if (ch == alvo_) {
                acertar(PONTOS_LETRA + sequencia_ * PONTOS_SEQUENCIA, "ACERTOU!");
                proximoAlvo();
            } else {
                errar("a letra era " + std::string(1, alvo_) + " (voce fez " + ch + ")");
            }
            break;
        case Modo::PALAVRA:
            if (palavra_.empty() || indicePalavra_ >= palavra_.size()) {
                palavra_ = novaPalavra();
                indicePalavra_ = 0;
            }
            if (ch == palavra_[indicePalavra_]) {
                ++indicePalavra_;
                if (indicePalavra_ >= palavra_.size()) {
                    acertar(PONTOS_LETRA + PONTOS_PALAVRA, "PALAVRA COMPLETA: " + palavra_);
                    palavra_ = novaPalavra();
                    indicePalavra_ = 0;
                } else {
                    acertar(PONTOS_LETRA, "");
                }
            } else {
                errar("era " + std::string(1, palavra_[indicePalavra_]) + " (voce fez " + ch + ")");
            }
            break;
        case Modo::LIVRE:
            textoLivre_ += ch;
            acertar(PONTOS_LIVRE, "");
            break;
        default:
            break;
    }
}

void Game::acertar(int pontos, const std::string& msg) {
    pontos_ += pontos;
    ++acertos_;
    ++sequencia_;
    melhorSequenciaSessao_ = std::max(melhorSequenciaSessao_, sequencia_);
    const double t = agoraSeg();
    verdeAte_ = t + 0.9;
    som_.tocarAcerto();

    cv::Point origem = (cardCx_ > 0) ? cv::Point(cardCx_, cardCy_)
                                     : cv::Point(quadro_.cols / 2, quadro_.rows / 2);
    moedas_.explodir(origem);

    if (pontos_ > rec_.recorde()) {
        rec_.salvar(pontos_);
        recordeAte_ = t + 3.0;
        som_.tocarRecorde();
        log("NOVO RECORDE: " + std::to_string(pontos_));
    }
    vermelhoAte_ = 0;
    mensagemFlash_ = msg;
    log("acerto +" + std::to_string(pontos) + " (total " + std::to_string(pontos_) + ")");
}

void Game::errar(const std::string& msg) {
    ++erros_;
    sequencia_ = 0;
    verdeAte_ = 0;
    vermelhoAte_ = agoraSeg() + 0.9;
    som_.tocarErro();
    mensagemFlash_ = msg;
    log("erro: " + msg);
}

void Game::proximoAlvo() {
    alvo_ = cfg_.alvo ? cfg_.alvo : MorseDecoder::letraAleatoria();
}

std::string Game::novaPalavra() {
    return PALAVRAS[std::rand() % NUM_PALAVRAS];
}

void Game::desenharHud(double t) {
    if (quadro_.empty()) return;
    const int W = quadro_.cols, H = quadro_.rows;
    const double esc = fatorEscala();
    auto S = [esc](double v) { return static_cast<int>(v * esc); };
    desenharFaixaSuperior();

    if (modo_ == Modo::PRATICA || modo_ == Modo::PALAVRA) {
        const char letra = (modo_ == Modo::PRATICA)
                               ? alvo_
                               : (indicePalavra_ < palavra_.size() ? palavra_[indicePalavra_] : 'A');
        cardCx_ = static_cast<int>(W * 0.30);
        cardCy_ = static_cast<int>(H * 0.43);
        const double altura = std::min(H * 0.42, W * 0.43);
        desenharPainelLetra(letra, cardCx_, cardCy_, altura);

        const int baseY = cardCy_ + static_cast<int>(altura / 2);
        const std::string buffer = dec_.bufferTexto();
        const int xCarta = cardCx_ - static_cast<int>(altura * 0.4);
        textoLegivel(quadro_, "LETRA ALVO", {xCarta, cardCy_ - static_cast<int>(altura / 2) - S(14)},
                     cv::FONT_HERSHEY_SIMPLEX, 0.62 * esc, cv::Scalar(240, 235, 220), 1);
        textoLegivel(quadro_, "SEU SINAL", {xCarta, baseY + S(32)},
                     cv::FONT_HERSHEY_SIMPLEX, 0.62 * esc, cv::Scalar(240, 235, 220), 1);
        if (buffer.empty()) {
            textoLegivel(quadro_, "Aguardando...", {xCarta, baseY + S(66)},
                         cv::FONT_HERSHEY_SIMPLEX, 0.65 * esc, cv::Scalar(210, 210, 210), 1);
        } else {
            const cv::Scalar cor = MorseDecoder::prefixoValido(buffer)
                                       ? cv::Scalar(0, 255, 120) : cv::Scalar(0, 80, 255);
            desenharSimbolos(buffer, cardCx_, baseY + S(60), 0.85 * esc, cor);
        }

        if (modo_ == Modo::PALAVRA) {
            desenharTextoCentral("palavra: " + palavra_.substr(0, indicePalavra_) +
                                     " [" + palavra_.substr(indicePalavra_) + "]",
                                 cv::Scalar(255, 255, 255), H - S(78), 0.85 * esc);
        }
    } else if (modo_ == Modo::LIVRE) {
        desenharTextoCentral("RADIO MORSE - envie qualquer letra",
                             cv::Scalar(255, 230, 120), H / 2 - S(26), 0.85 * esc);
        const int charWidth = cv::getTextSize("W", cv::FONT_HERSHEY_SIMPLEX, 1.15 * esc, 2, nullptr).width;
        const size_t limite = std::max(1, (W - S(48)) / std::max(1, charWidth));
        const std::string visivel = textoLivre_.substr(textoLivre_.size() - std::min(limite, textoLivre_.size()));
        desenharTextoCentral(visivel.empty() ? "( ... )" : visivel,
                             cv::Scalar(255, 255, 255), H / 2 + S(46), 1.15 * esc);
        desenharSimbolos(dec_.bufferTexto(), W / 2, H / 2 + S(112), 1.5 * esc, cv::Scalar(0, 255, 120));
    }

    moedas_.desenhar(quadro_);
    desenharEnvio(t);
    desenharStatusMao(t);


    if (t < verdeAte_) {
        cv::rectangle(quadro_, cv::Rect(0, 0, W, H), cv::Scalar(0, 255, 0), 16);
        if (!check_.empty() && cardCx_ > 0)
            sobrepor(quadro_, check_, cardCx_ - S(36),
                     cardCy_ - static_cast<int>(H * 0.21) - S(36), 0.85 * esc);
    }
    if (t < vermelhoAte_) {
        cv::rectangle(quadro_, cv::Rect(0, 0, W, H), cv::Scalar(0, 0, 255), 16);
    }
    if (!mensagemFlash_.empty() && (t < verdeAte_ || t < vermelhoAte_)) {
        desenharFaixa(mensagemFlash_,
                      (t < verdeAte_ ? cv::Scalar(0, 255, 0) : cv::Scalar(0, 0, 255)),
                      static_cast<int>(H * 0.78), 0.9 * esc);
    }
    if (t < recordeAte_) {
        desenharFaixa("NOVO RECORDE!", cv::Scalar(0, 255, 255), static_cast<int>(H * 0.32), 0.85 * esc);
    }


    desenharTextoCentral(cfg_.modo == 0 ? "ESC menu  |  Q sair" : "ESC ou Q para sair",
                         cv::Scalar(150, 150, 160), H - S(16), 0.5 * esc, 1);
}

void Game::desenharEnvio(double t) {
    if (quadro_.empty()) return;
    const int W = quadro_.cols, H = quadro_.rows;
    const double esc = fatorEscala();
    auto S = [esc](double v) { return static_cast<int>(v * esc); };

    // Flash do último símbolo ou letra enviados (topo, centro).
    const int flashY = static_cast<int>(H * 0.135);
    if (t < letraConfirmadaAte_ && letraConfirmada_ != '\0') {
        const double a = std::max(0.0, std::min((letraConfirmadaAte_ - t) / 0.9, 1.0));
        const std::string s(1, letraConfirmada_);
        const cv::Size sz = cv::getTextSize(s, cv::FONT_HERSHEY_SIMPLEX, 2.0 * esc, 3, nullptr);
        textoLegivel(quadro_, s, cv::Point((W - sz.width) / 2, flashY + sz.height / 2),
                    cv::FONT_HERSHEY_SIMPLEX, 2.0 * esc, fade(cv::Scalar(80, 220, 255), a),
                    std::max(2, S(3)));
    } else if (t < simboloEnviadoAte_ && simboloEnviado_ != '\0') {
        const double a = std::max(0.0, std::min((simboloEnviadoAte_ - t) / 0.45, 1.0));
        desenharSimbolos(std::string(1, simboloEnviado_), W / 2, flashY, 3.0 * esc,
                         fade(cv::Scalar(80, 220, 255), a));
    }

    // Barra que drena até a confirmação da letra.
    if (!dec_.vazio() && (teclado_ || (det_.temMao() && det_.estado() == HandDetector::Estado::ABERTA))) {
        const double restante = GAP_LETRA_MS - 1000.0 * (t - tUltimoSimboloSeg_);
        const double frac = std::max(0.0, std::min(restante / GAP_LETRA_MS, 1.0));
        const int bw = static_cast<int>(0.30 * W);
        const int bh = std::max(5, S(7));
        const int bx = (W - bw) / 2, by = static_cast<int>(H * 0.20);
        retanguloTranslucido(quadro_, cv::Rect(bx, by, bw, bh), cv::Scalar(60, 60, 80), 0.7);
        retanguloTranslucido(quadro_, cv::Rect(bx, by, static_cast<int>(bw * frac), bh),
                             cv::Scalar(0, 220, 120), 0.95);
    }
}

cv::Rect Game::linhaMenu(int opcao) const {
    const double esc = fatorEscala();
    const int largura = static_cast<int>(600 * esc);
    const int altura = std::max(1, static_cast<int>(56 * esc));
    const int passo = static_cast<int>(66 * esc);
    return {(quadro_.cols - largura) / 2, quadro_.rows / 2 - 2 * passo - altura / 2 + (opcao - 1) * passo,
            largura, altura};
}

void Game::mouseMenu(int evento, int x, int y, int, void* contexto) {
    if (evento != cv::EVENT_MOUSEMOVE && evento != cv::EVENT_LBUTTONUP) return;
    auto& jogo = *static_cast<Game*>(contexto);
    for (int i = 1; i <= 5; ++i) {
        if (jogo.linhaMenu(i).contains(cv::Point(x, y))) {
            jogo.selecaoMenu_ = i;
            if (evento == cv::EVENT_LBUTTONUP) jogo.cliqueMenu_ = i;
            break;
        }
    }
}

void Game::desenharMenu() {
    const int W = quadro_.cols, H = quadro_.rows;
    const double esc = fatorEscala();
    auto S = [esc](double n) { return static_cast<int>(n * esc); };
    const cv::Scalar destaque(115, 226, 250), branco(245, 245, 245), suave(198, 203, 205);
    const auto topo = linhaMenu(1);
    const auto fim = linhaMenu(5);
    retanguloTranslucido(quadro_, {0, 0, W, H}, cv::Scalar(24, 27, 33), 0.82);
    desenharTextoCentral("Codigo Morse", branco, topo.y - S(65), 1.65 * esc, std::max(1, S(3)));
    desenharTextoCentral("Recorde: " + std::to_string(rec_.recorde()) +
                         (teclado_ ? "   |   Teclado" : "   |   Gestos da mao"),
                         suave, topo.y - S(24), 0.65 * esc);
    const char* nomes[] = {"Praticar letra", "Soletrar palavra", "Radio Morse", "Estatisticas", "Sair"};
    for (int i = 1; i <= 5; ++i) {
        const cv::Rect r = linhaMenu(i);
        const bool ativo = i == selecaoMenu_;
        cv::rectangle(quadro_, r, ativo ? cv::Scalar(63, 66, 53) : cv::Scalar(45, 44, 41), cv::FILLED);
        if (ativo) cv::rectangle(quadro_, r, destaque, std::max(1, S(2)));
        const int y = r.y + S(36);
        cv::putText(quadro_, std::to_string(i), {r.x + S(20), y}, cv::FONT_HERSHEY_SIMPLEX,
                    0.62 * esc, destaque, std::max(1, S(2)), cv::LINE_AA);
        cv::putText(quadro_, nomes[i - 1], {r.x + S(70), y}, cv::FONT_HERSHEY_SIMPLEX,
                    0.78 * esc, branco, std::max(1, S(2)), cv::LINE_AA);
    }
    desenharTextoCentral("Clique ou tecle 1-5  |  W/S e Enter", suave,
                         fim.br().y + S(44), 0.58 * esc, 1);
}

void Game::desenharPainelLetra(char letra, int cx, int cy, double altura) {
    const int hCarta = std::max(1, static_cast<int>(altura));
    if (letra != cartaAtual_ || cartaEscalada_.rows != hCarta) {
        const cv::Mat carta = cartas_.carta(letra);
        cartaAtual_ = letra;
        cartaEscalada_.release();
        if (!carta.empty()) {
            const int largura = std::max(1, hCarta * carta.cols / carta.rows);
            cv::resize(carta, cartaEscalada_, {largura, hCarta}, 0, 0, cv::INTER_AREA);
        }
    }
    if (!cartaEscalada_.empty()) {
        sobrepor(quadro_, cartaEscalada_, cx - cartaEscalada_.cols / 2, cy - hCarta / 2);
        return;
    }
    const int w = static_cast<int>(altura * 0.8), h = static_cast<int>(altura);
    cv::Rect r(cx - w / 2, cy - h / 2, w, h);
    retanguloTranslucido(quadro_, r, cv::Scalar(18, 22, 40), 0.55);
    cv::rectangle(quadro_, r, cv::Scalar(80, 200, 255), 3);
    const double f = altura / 120.0;
    textoLegivel(quadro_, std::string(1, letra), cv::Point(cx - 30, cy + 30),
                cv::FONT_HERSHEY_SIMPLEX, 2.4 * f, cv::Scalar(255, 255, 255), 4);
    textoLegivel(quadro_, cartas_.codigo(letra), cv::Point(cx - 30, cy + 60),
                cv::FONT_HERSHEY_SIMPLEX, 0.9 * f, cv::Scalar(80, 220, 255), 2);
}

void Game::desenharSimbolos(const std::string& codigo, int cx, int cy, double escala, cv::Scalar cor) {
    if (codigo.empty()) return;
    const double raio = 10 * escala, tracoL = 30 * escala, tracoA = 12 * escala, esp = 16 * escala;
    double total = 0.0;
    for (char c : codigo) total += (c == '.' ? 2 * raio : tracoL) + esp;
    total -= esp;
    double x = cx - total / 2.0;
    for (char c : codigo) {
        if (c == '.') {
            cv::circle(quadro_, cv::Point(static_cast<int>(x + raio), cy),
                       static_cast<int>(raio), cor, -1);
            x += 2 * raio + esp;
        } else {
            cv::Rect rr(static_cast<int>(x), cy - static_cast<int>(tracoA / 2),
                        static_cast<int>(tracoL), static_cast<int>(tracoA));
            cv::rectangle(quadro_, rr, cor, -1);
            x += tracoL + esp;
        }
    }
}

void Game::desenharTextoCentral(const std::string& texto, cv::Scalar cor, int y, double escala, int espessura) {
    if (texto.empty()) return;
    cv::Size sz = cv::getTextSize(texto, cv::FONT_HERSHEY_SIMPLEX, escala, espessura, nullptr);
    const int largura = std::max(1, static_cast<int>(quadro_.cols * 0.94));
    if (sz.width > largura) {
        escala *= static_cast<double>(largura) / sz.width;
        sz = cv::getTextSize(texto, cv::FONT_HERSHEY_SIMPLEX, escala, espessura, nullptr);
    }
    textoLegivel(quadro_, texto, cv::Point((quadro_.cols - sz.width) / 2, y),
                cv::FONT_HERSHEY_SIMPLEX, escala, cor, espessura);
}

void Game::desenharFaixa(const std::string& texto, cv::Scalar cor, int y, double escala) {
    if (texto.empty()) return;
    const double esc = fatorEscala();
    const int th = std::max(1, static_cast<int>(2 * esc));
    const cv::Size sz = cv::getTextSize(texto, cv::FONT_HERSHEY_SIMPLEX, escala, th, nullptr);
    const int padX = static_cast<int>(20 * esc), padY = static_cast<int>(12 * esc);
    int cx = (quadro_.cols - sz.width) / 2 - padX;
    int w = sz.width + 2 * padX, h = sz.height + 2 * padY;
    cv::Rect r(cx, y - h / 2, w, h);
    retanguloTranslucido(quadro_, r, cv::Scalar(20, 20, 28), 0.55);
    textoLegivel(quadro_, texto, cv::Point(cx + padX, y + sz.height / 2 - padY / 3),
                cv::FONT_HERSHEY_SIMPLEX, escala, cor, th);
}

void Game::desenharFaixaSuperior() {
    const double esc = fatorEscala();
    auto S = [esc](double v) { return static_cast<int>(v * esc); };
    const int barH = std::min(quadro_.rows, S(50));
    cv::Rect r(0, 0, quadro_.cols, barH);
    retanguloTranslucido(quadro_, r, cv::Scalar(20, 22, 32), 0.6);

    std::string modoNome = "MENU";
    if (modo_ == Modo::PRATICA) modoNome = "PRATICAR LETRA";
    else if (modo_ == Modo::PALAVRA) modoNome = "SOLETRAR PALAVRA";
    else if (modo_ == Modo::LIVRE) modoNome = "RADIO MORSE";

    char buf[128];
    std::snprintf(buf, sizeof(buf), "PONTOS: %d   RECORDE: %d", pontos_, rec_.recorde());
    textoLegivel(quadro_, buf, cv::Point(S(14), S(32)), cv::FONT_HERSHEY_SIMPLEX, 0.6 * esc,
                cv::Scalar(255, 255, 255), std::max(1, S(2)));
    const cv::Size sz = cv::getTextSize(modoNome, cv::FONT_HERSHEY_SIMPLEX, 0.55 * esc, 1, nullptr);
    textoLegivel(quadro_, modoNome, cv::Point(quadro_.cols - sz.width - S(14), S(32)),
                cv::FONT_HERSHEY_SIMPLEX, 0.55 * esc, cv::Scalar(120, 220, 255), 1);
}

void Game::desenharStatusMao(double t) {
    const double esc = fatorEscala();
    auto S = [esc](double v) { return static_cast<int>(v * esc); };
    const int W = quadro_.cols;
    const int pw = S(300), ph = teclado_ ? S(82) : S(165);
    cv::Rect r(W - pw - S(12), S(72), pw, ph);
    retanguloTranslucido(quadro_, r, cv::Scalar(20, 22, 32), 0.72);
    const int x = r.x, y = r.y;

    // 1) Estado da mão.
    cv::Scalar cor;
    std::string estado;
    const HandDetector::Estado e = det_.estado();
    if (teclado_) { cor = cv::Scalar(0, 200, 255); estado = "TECLADO"; }
    else if (e == HandDetector::Estado::FECHADA) { cor = cv::Scalar(0, 215, 255); estado = "MAO FECHADA"; }
    else if (e == HandDetector::Estado::ABERTA) { cor = cv::Scalar(0, 255, 120); estado = "MAO ABERTA"; }
    else { cor = cv::Scalar(120, 120, 140); estado = "SEM MAO"; }

    cv::circle(quadro_, cv::Point(x + S(18), y + S(22)), std::max(6, S(9)), cor, -1);
    textoLegivel(quadro_, estado, cv::Point(x + S(34), y + S(28)), cv::FONT_HERSHEY_SIMPLEX,
                0.6 * esc, cor, std::max(1, S(2)));

    if (teclado_) {
        textoLegivel(quadro_, ". ponto   - traco   espaco envia", {x + S(14), y + S(61)},
                     cv::FONT_HERSHEY_SIMPLEX, 0.50 * esc, cv::Scalar(225, 225, 225), 1);
        return;
    }

    // 2) Medidor ponto/traço: duas zonas + marcador móvel.
    const int barX = x + S(14), barY = y + S(46), barW = pw - S(28), barH = std::max(16, S(28));
    cv::rectangle(quadro_, cv::Rect(barX, barY, barW / 2, barH), cv::Scalar(0, 120, 60), -1);
    cv::rectangle(quadro_, cv::Rect(barX + barW / 2, barY, barW - barW / 2, barH),
                  cv::Scalar(140, 80, 0), -1);
    textoLegivel(quadro_, "PONTO", cv::Point(barX + S(10), barY + S(19)), cv::FONT_HERSHEY_SIMPLEX,
                0.5 * esc, cv::Scalar(255, 255, 255), std::max(1, S(2)));
    textoLegivel(quadro_, "TRACO", cv::Point(barX + barW / 2 + S(10), barY + S(19)),
                cv::FONT_HERSHEY_SIMPLEX, 0.5 * esc, cv::Scalar(255, 255, 255), std::max(1, S(2)));
    cv::rectangle(quadro_, cv::Rect(barX, barY, barW, barH), cv::Scalar(255, 255, 255), 1);

    double durMs = 0.0;
    const bool segurando = !teclado_ && fechadaAntes_;
    if (segurando) durMs = 1000.0 * (t - tFechouSeg_);
    const double frac = std::max(0.0, std::min(durMs / (2.0 * PONTO_MAXIMO_MS), 1.0));
    const int mx = barX + static_cast<int>(frac * barW);
    cv::line(quadro_, cv::Point(mx, barY - S(4)), cv::Point(mx, barY + barH + S(4)),
             cv::Scalar(255, 255, 255), std::max(2, S(3)));

    // 3) Rótulo grande PONTO/TRACO + duração.
    const std::string rotulo = (durMs > PONTO_MAXIMO_MS) ? "TRACO" : "PONTO";
    const cv::Scalar corRot = (durMs > PONTO_MAXIMO_MS) ? cv::Scalar(0, 180, 255) : cv::Scalar(0, 255, 120);
    if (segurando) {
        textoLegivel(quadro_, rotulo, cv::Point(x + S(14), barY + barH + S(26)),
                cv::FONT_HERSHEY_SIMPLEX, 0.8 * esc, corRot, std::max(1, S(2)));
        textoLegivel(quadro_, std::to_string(static_cast<int>(durMs)) + " ms",
                cv::Point(x + S(104), barY + barH + S(26)), cv::FONT_HERSHEY_SIMPLEX, 0.5 * esc,
                cv::Scalar(220, 220, 220), 1);
    }

    // 4) Dica de status: o que fazer agora.
    std::string dica;
    if (!dec_.vazio() && e == HandDetector::Estado::ABERTA) {
        double restante = GAP_LETRA_MS - 1000.0 * (t - tUltimoSimboloSeg_);
        if (restante < 0.0) restante = 0.0;
        char b[64];
        std::snprintf(b, sizeof(b), "confirma em %.1f s", restante / 1000.0);
        dica = b;
    } else if (segurando) {
        dica = "solte para registrar";
    } else if (e == HandDetector::Estado::NENHUMA) {
        dica = det_.modelosProntos() ? "aproxime a mao" : "modelo nao carregado";
    } else {
        dica = "rapido = ponto | segure = traco";
    }
    textoLegivel(quadro_, dica, cv::Point(x + S(14), y + ph - S(14)), cv::FONT_HERSHEY_SIMPLEX,
                0.46 * esc, cv::Scalar(200, 200, 200), 1);
}
