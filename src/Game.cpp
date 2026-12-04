#include "Game.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <iostream>
#include <thread>

#include "Overlay.h"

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
}  // namespace

Game::Game(const Config& cfg) : cfg_(cfg) {
    std::srand(static_cast<unsigned>(std::time(nullptr)));
}

double Game::agoraSeg() const {
    return std::chrono::duration<double>(Relogio::now() - tInicioPonto_).count();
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
    som_ = SoundPlayer(!cfg_.semSom);

    // Valida a configuração antes de abrir qualquer coisa.
    if (cfg_.semTela && cfg_.modo == 0) {
        std::cerr << "[MORSE] --headless precisa de um modo "
                     "(--pratica, --palavra ou --livre)\n";
        return 2;
    }

    const std::string assets = cfg_.assetsDir.empty() ? LetterCards::diretorioPadrao() : cfg_.assetsDir;
    cartas_.carregar(assets);
    det_.carregarModelos(assets);
    if (!assets.empty()) {
        moedas_.carregar(assets + "/moeda.png");
        check_ = cv::imread(assets + "/check.png", cv::IMREAD_UNCHANGED);
    }
    if (cfg_.semTela) std::filesystem::create_directories("captura");

    if (!cfg_.video.empty()) {
        cap_.open(cfg_.video);
        if (!cap_.isOpened()) {
            std::cerr << "[MORSE] nao consegui abrir o video: " << cfg_.video << "\n";
            return 1;
        }
    } else {
        cap_.open(cfg_.indiceCamera);
    }
    teclado_ = !cap_.isOpened();
    if (cfg_.video.empty() && teclado_) {
        std::cout << "[MORSE] camera indisponivel -> modo teclado ('.'=ponto '-'=traco espaco=confirmar)\n";
    }
    if (!cfg_.semTela) cv::namedWindow(JANELA, cv::WINDOW_NORMAL);

    if (cfg_.modo != 0) {
        executarSessao(static_cast<Modo>(cfg_.modo));
        return 0;
    }

    // Menu: o programa roda indefinidamente ate o usuario escolher sair.
    while (!sair_) {
        int sel = executarMenu();
        if (sel < 0) break;
        if (sel >= 1 && sel <= 3) executarSessao(static_cast<Modo>(sel));
    }
    log("record final: " + std::to_string(rec_.recorde()) + " (arquivo " +
        rec_.caminhoArquivo() + ")");
    return 0;
}

int Game::executarMenu() {
    while (true) {
        const double inicioLoop = agoraSeg();
        if (!obterQuadro() || quadro_.empty()) {
            quadro_ = cv::Mat(540, 960, CV_8UC3, cv::Scalar(24, 26, 38));
        } else {
            cv::flip(quadro_, quadro_, 1);  // espelho
        }
        desenharMenu(agoraSeg());
        if (!cfg_.semTela) cv::imshow(JANELA, quadro_);
        int k = cv::waitKey(cfg_.semTela ? 1 : 30) & 0xFF;
        sincronizar(inicioLoop);
        if (k == 27 || k == 'q' || k == '4') return -1;
        if (k == '1') return 1;
        if (k == '2') return 2;
        if (k == '3') return 3;
    }
    return -1;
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
    quadroNum_ = 0;

    if (modo_ == Modo::PRATICA) proximoAlvo();
    if (modo_ == Modo::PALAVRA) { palavra_ = novaPalavra(); indicePalavra_ = 0; }

    log("sessao iniciada (modo " + std::to_string(static_cast<int>(modo_)) + ")");

    while (!sair_) {
        const double inicioLoop = agoraSeg();
        if (!obterQuadro() || quadro_.empty()) {
            if (!teclado_) break;
            quadro_ = cv::Mat(540, 960, CV_8UC3, cv::Scalar(24, 26, 38));
        }
        cv::flip(quadro_, quadro_, 1);  // MODO ESPELHO (usabilidade)

        const double t = agoraSeg();
        HandDetector::Info inf;
        if (!teclado_) inf = det_.atualizar(quadro_);
        processarGestos(inf, t);
        desenharHud(t);

        if (cfg_.debug && !teclado_ && quadroNum_ % 10 == 0) {
            std::cout << "[DEBUG] estado=" << static_cast<int>(inf.estado)
                      << " conf=" << inf.confianca
                      << " area%=" << inf.areaPct << "\n";
        }
        if (cfg_.debug) det_.desenharDebug(quadro_, true);

        if (cfg_.semTela) {
            if (quadroNum_ % 10 == 0) {
                char nome[64];
                std::snprintf(nome, sizeof(nome), "captura/frame_%06ld.png", quadroNum_);
                cv::imwrite(nome, quadro_);
            }
        } else {
            cv::imshow(JANELA, quadro_);
        }

        int k = cv::waitKey(cfg_.semTela ? 1 : 15) & 0xFF;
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

    std::cout << "[MORSE] fim da sessao: pontos=" << pontos_
              << " acertos=" << acertos_ << " erros=" << erros_
              << " record=" << rec_.recorde() << "\n";
}

void Game::processarGestos(const HandDetector::Info& inf, double t) {
    const bool fechada = inf.estado == HandDetector::Estado::FECHADA;
    const bool aberta = inf.estado == HandDetector::Estado::ABERTA;

    if (fechada && !fechadaAntes_) tFechouSeg_ = t;
    if (!fechada && fechadaAntes_) {
        const double dur = 1000.0 * (t - tFechouSeg_);
        if (dur >= FECHADO_MINIMO_MS) {
            if (dur <= PONTO_MAXIMO_MS) emitirPonto();
            else emitirTraco();
        }
    }
    fechadaAntes_ = fechada;

    if (aberta || teclado_) {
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
    tUltimoSimboloSeg_ = agoraSeg();
    som_.tocarPonto();
    if (cfg_.debug) log("ponto -> buffer [" + dec_.bufferTexto() + "]");
}

void Game::emitirTraco() {
    dec_.adicionarTraco();
    tUltimoSimboloSeg_ = agoraSeg();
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
                acertar(PONTOS_LETRA, "");
                ++indicePalavra_;
                if (indicePalavra_ >= palavra_.size()) {
                    acertar(PONTOS_PALAVRA, "PALAVRA COMPLETA: " + palavra_);
                    palavra_ = novaPalavra();
                    indicePalavra_ = 0;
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
    if (!msg.empty()) mensagemFlash_ = msg;
    log("acerto +" + std::to_string(pontos) + " (total " + std::to_string(pontos_) + ")");
}

void Game::errar(const std::string& msg) {
    ++erros_;
    sequencia_ = 0;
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
    desenharFaixaSuperior();

    if (modo_ == Modo::PRATICA || modo_ == Modo::PALAVRA) {
        const char letra = (modo_ == Modo::PRATICA)
                               ? alvo_
                               : (indicePalavra_ < palavra_.size() ? palavra_[indicePalavra_] : 'A');
        cardCx_ = static_cast<int>(W * 0.30);
        cardCy_ = static_cast<int>(H * 0.44);
        desenharPainelLetra(letra, cardCx_, cardCy_, H * 0.52);

        desenharSimbolos(cartas_.codigo(letra), cardCx_,
                         cardCy_ + static_cast<int>(H * 0.26) + 40, 1.6,
                         cv::Scalar(80, 220, 255));
        if (!dec_.vazio()) {
            cv::Scalar corBuf = MorseDecoder::prefixoValido(dec_.bufferTexto())
                                    ? cv::Scalar(0, 255, 120)
                                    : cv::Scalar(0, 60, 255);
            desenharSimbolos(dec_.bufferTexto(), cardCx_,
                             cardCy_ + static_cast<int>(H * 0.26) + 90, 1.4, corBuf);
        }

        if (modo_ == Modo::PALAVRA) {
            desenharTextoCentral("palavra: " + palavra_.substr(0, indicePalavra_) +
                                     " [" + palavra_.substr(indicePalavra_) + "]",
                                 cv::Scalar(255, 255, 255), H - 80, 0.9);
        }
    } else if (modo_ == Modo::LIVRE) {
        desenharTextoCentral("RADIO MORSE - envie qualquer letra", cv::Scalar(255, 230, 120), 150, 1.1);
        std::string visivel = textoLivre_.size() > 60 ? textoLivre_.substr(textoLivre_.size() - 60)
                                                      : textoLivre_;
        desenharTextoCentral(visivel.empty() ? "( ... )" : visivel,
                             cv::Scalar(255, 255, 255), 260, 1.4);
        desenharSimbolos(dec_.bufferTexto(), W / 2, 360, 1.6, cv::Scalar(0, 255, 120));
    }

    desenharStatusMao(t);

    // Rastreador da mão (caixa + centro).
    if (!teclado_) det_.desenharTracker(quadro_);

    if (t < verdeAte_) {
        cv::rectangle(quadro_, cv::Rect(0, 0, W, H), cv::Scalar(0, 255, 0), 16);
        if (!check_.empty() && cardCx_ > 0)
            sobrepor(quadro_, check_, cardCx_ - 40, cardCy_ - static_cast<int>(H * 0.26) - 60, 0.9);
    }
    if (t < vermelhoAte_) {
        cv::rectangle(quadro_, cv::Rect(0, 0, W, H), cv::Scalar(0, 0, 255), 16);
    }
    if (!mensagemFlash_.empty() && (t < verdeAte_ || t < vermelhoAte_)) {
        desenharFaixa(mensagemFlash_,
                      (t < verdeAte_ ? cv::Scalar(0, 255, 0) : cv::Scalar(0, 0, 255)),
                      static_cast<int>(H * 0.72), 1.0);
    }
    if (t < recordeAte_) {
        desenharFaixa("NOVO RECORD!", cv::Scalar(0, 255, 255), static_cast<int>(H * 0.30), 1.3);
    }

    moedas_.atualizar(1.0 / 30.0);
    moedas_.desenhar(quadro_);

    desenharTextoCentral(teclado_ ? "ESC menu | . ponto | - traco | espaco confirma | q sair"
                                  : "ESC menu | q sair",
                         cv::Scalar(150, 150, 160), H - 18, 0.5, 1);
}

void Game::desenharMenu(double) {
    if (quadro_.empty()) return;
    const int W = quadro_.cols, H = quadro_.rows;
    retanguloTranslucido(quadro_, cv::Rect(0, 0, W, H), cv::Scalar(24, 26, 38), 0.55);

    desenharTextoCentral("C O D I G O   M O R S E", cv::Scalar(120, 220, 255), 110, 1.6, 3);
    desenharTextoCentral("telegrafia por gestos com a mao", cv::Scalar(220, 220, 220), 150, 0.7);

    int y = 220;
    struct Opcao { const char* tecla; const char* texto; };
    const Opcao opcoes[] = {
        {"1", "Praticar letra (a imagem mostra a letra -> voce faz o codigo)"},
        {"2", "Soletrar palavra (letra por letra)"},
        {"3", "Radio Morse (decodifica tudo o que voce enviar)"},
        {"4", "Sair"},
    };
    for (const auto& o : opcoes) {
        cv::putText(quadro_, std::string(o.tecla) + " - " + o.texto,
                    cv::Point(W / 2 - 320, y), cv::FONT_HERSHEY_SIMPLEX, 0.7,
                    cv::Scalar(255, 255, 255), 2);
        y += 46;
    }

    desenharTextoCentral("RECORD: " + std::to_string(rec_.recorde()),
                         cv::Scalar(255, 230, 120), y + 30, 0.9, 2);

    if (teclado_)
        desenharTextoCentral("SEM CAMERA: use o teclado ( . = ponto, - = traco, espaco = confirmar )",
                             cv::Scalar(255, 170, 80), y + 70, 0.55);
    else
        desenharTextoCentral("feche a mao rapidamente = PONTO | segure = TRACO",
                             cv::Scalar(200, 200, 200), y + 70, 0.55);
}

void Game::desenharPainelLetra(char letra, int cx, int cy, double altura) {
    cv::Mat carta = cartas_.carta(letra);
    if (!carta.empty()) {
        const double escala = altura / carta.rows;
        const int w = static_cast<int>(carta.cols * escala);
        sobrepor(quadro_, carta, cx - w / 2, cy - static_cast<int>(altura / 2), escala);
        return;
    }
    const int w = static_cast<int>(altura * 0.8), h = static_cast<int>(altura);
    cv::Rect r(cx - w / 2, cy - h / 2, w, h);
    retanguloTranslucido(quadro_, r, cv::Scalar(18, 22, 40), 0.55);
    cv::rectangle(quadro_, r, cv::Scalar(80, 200, 255), 3);
    const double f = altura / 120.0;
    cv::putText(quadro_, std::string(1, letra), cv::Point(cx - 30, cy + 30),
                cv::FONT_HERSHEY_SIMPLEX, 2.4 * f, cv::Scalar(255, 255, 255), 4);
    cv::putText(quadro_, cartas_.codigo(letra), cv::Point(cx - 30, cy + 60),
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
    const cv::Size sz = cv::getTextSize(texto, cv::FONT_HERSHEY_SIMPLEX, escala, espessura, nullptr);
    cv::putText(quadro_, texto, cv::Point((quadro_.cols - sz.width) / 2, y),
                cv::FONT_HERSHEY_SIMPLEX, escala, cor, espessura);
}

void Game::desenharFaixa(const std::string& texto, cv::Scalar cor, int y, double escala) {
    if (texto.empty()) return;
    const cv::Size sz = cv::getTextSize(texto, cv::FONT_HERSHEY_SIMPLEX, escala, 2, nullptr);
    int cx = (quadro_.cols - sz.width) / 2 - 20;
    int w = sz.width + 40, h = sz.height + 24;
    cv::Rect r(cx, y - h / 2, w, h);
    retanguloTranslucido(quadro_, r, cv::Scalar(20, 20, 28), 0.55);
    cv::putText(quadro_, texto, cv::Point(cx + 20, y + sz.height / 2 - 4),
                cv::FONT_HERSHEY_SIMPLEX, escala, cor, 2);
}

void Game::desenharFaixaSuperior() {
    cv::Rect r(0, 0, quadro_.cols, std::min(quadro_.rows, 52));
    retanguloTranslucido(quadro_, r, cv::Scalar(20, 22, 32), 0.6);

    std::string modoNome = "MENU";
    if (modo_ == Modo::PRATICA) modoNome = "PRATICAR LETRA";
    else if (modo_ == Modo::PALAVRA) modoNome = "SOLETRAR PALAVRA";
    else if (modo_ == Modo::LIVRE) modoNome = "RADIO MORSE";

    char buf[128];
    std::snprintf(buf, sizeof(buf), "PONTOS: %d   RECORD: %d", pontos_, rec_.recorde());
    cv::putText(quadro_, buf, cv::Point(16, 34), cv::FONT_HERSHEY_SIMPLEX, 0.65,
                cv::Scalar(255, 255, 255), 2);
    const cv::Size sz = cv::getTextSize(modoNome, cv::FONT_HERSHEY_SIMPLEX, 0.6, 1, nullptr);
    cv::putText(quadro_, modoNome, cv::Point(quadro_.cols - sz.width - 16, 34),
                cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(120, 220, 255), 1);
}

void Game::desenharStatusMao(double t) {
    const int W = quadro_.cols;
    const int pw = 320, ph = 180;
    cv::Rect r(W - pw - 12, 80, pw, ph);
    retanguloTranslucido(quadro_, r, cv::Scalar(20, 22, 32), 0.72);
    const int x = r.x, y = r.y;

    // 1) Estado da mão.
    cv::Scalar cor;
    std::string estado;
    const HandDetector::Estado e = det_.estado();
    if (teclado_) { cor = cv::Scalar(0, 200, 255); estado = "TECLADO"; }
    else if (e == HandDetector::Estado::FECHADA) { cor = cv::Scalar(0, 215, 255); estado = "MAO FECHADA"; }
    else if (e == HandDetector::Estado::ABERTA) { cor = cv::Scalar(0, 255, 120); estado = "MAO ABERTA"; }
    else { cor = cv::Scalar(120, 120, 140); estado = "SEM MAO DETECTADA"; }

    cv::circle(quadro_, cv::Point(x + 20, y + 26), 10, cor, -1);
    cv::putText(quadro_, estado, cv::Point(x + 42, y + 32), cv::FONT_HERSHEY_SIMPLEX, 0.7, cor, 2);

    // 2) Medidor ponto/traço: duas zonas + marcador móvel.
    const int barX = x + 16, barY = y + 52, barW = pw - 32, barH = 32;
    cv::rectangle(quadro_, cv::Rect(barX, barY, barW / 2, barH), cv::Scalar(0, 120, 60), -1);
    cv::rectangle(quadro_, cv::Rect(barX + barW / 2, barY, barW - barW / 2, barH),
                  cv::Scalar(140, 80, 0), -1);
    cv::putText(quadro_, "PONTO", cv::Point(barX + 12, barY + 22), cv::FONT_HERSHEY_SIMPLEX, 0.55,
                cv::Scalar(255, 255, 255), 2);
    cv::putText(quadro_, "TRACO", cv::Point(barX + barW / 2 + 12, barY + 22),
                cv::FONT_HERSHEY_SIMPLEX, 0.55, cv::Scalar(255, 255, 255), 2);
    cv::rectangle(quadro_, cv::Rect(barX, barY, barW, barH), cv::Scalar(255, 255, 255), 1);

    double durMs = 0.0;
    const bool segurando = !teclado_ && fechadaAntes_;
    if (segurando) durMs = 1000.0 * (t - tFechouSeg_);
    const double frac = std::max(0.0, std::min(durMs / (2.0 * PONTO_MAXIMO_MS), 1.0));
    const int mx = barX + static_cast<int>(frac * barW);
    cv::line(quadro_, cv::Point(mx, barY - 5), cv::Point(mx, barY + barH + 5),
             cv::Scalar(255, 255, 255), 3);

    // 3) Rótulo grande PONTO/TRACO + duração.
    const std::string rotulo = (durMs > PONTO_MAXIMO_MS) ? "TRACO" : "PONTO";
    const cv::Scalar corRot = (durMs > PONTO_MAXIMO_MS) ? cv::Scalar(0, 180, 255) : cv::Scalar(0, 255, 120);
    cv::putText(quadro_, rotulo, cv::Point(x + 16, barY + barH + 34), cv::FONT_HERSHEY_SIMPLEX, 0.9, corRot, 2);
    cv::putText(quadro_, std::to_string(static_cast<int>(durMs)) + " ms",
                cv::Point(x + 120, barY + barH + 34), cv::FONT_HERSHEY_SIMPLEX, 0.55,
                cv::Scalar(220, 220, 220), 1);

    // 4) Dica de status: o que fazer agora.
    std::string dica;
    if (!dec_.vazio() && (e == HandDetector::Estado::ABERTA || teclado_)) {
        double restante = GAP_LETRA_MS - 1000.0 * (t - tUltimoSimboloSeg_);
        if (restante < 0.0) restante = 0.0;
        char b[64];
        std::snprintf(b, sizeof(b), "letra confirma em %.1f s", restante / 1000.0);
        dica = b;
    } else if (segurando) {
        dica = "solte para registrar o simbolo";
    } else if (teclado_) {
        dica = ". ponto | - traco | espaco confirma";
    } else if (e == HandDetector::Estado::NENHUMA) {
        dica = det_.modelosProntos() ? "aproxime a mao"
                                     : "modelo nao carregado";
    } else {
        dica = "feche rapido = ponto | segure = traco";
    }
    cv::putText(quadro_, dica, cv::Point(x + 16, y + ph - 22), cv::FONT_HERSHEY_SIMPLEX, 0.5,
                cv::Scalar(200, 200, 200), 1);
}
