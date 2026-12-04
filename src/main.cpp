#include <iostream>
#include <string>

#include "Game.h"

static void ajuda() {
    std::cout <<
        "Codigo Morse por gestos (OpenCV)\n"
        "Uso: morse [opcoes]\n"
        "  --video <arquivo>   usar um arquivo de video em vez da camera\n"
        "  --camera <n>        indice da camera (padrao 0)\n"
        "  --assets <dir>      diretorio de assets (padrao: autodetectar)\n"
        "  --pratica | --palavra | --livre   pular o menu\n"
        "  --alvo <letra>      forca a letra alvo (testes)\n"
        "  --rodadas <n>       parar apos n letras decodificadas (testes)\n"
        "  --teclado           jogar sem abrir a camera\n"
        "  --diagnostico       verificar imagens e modelos sem abrir a camera\n"
        "  --headless          sem janela; salva frames em captura/\n"
        "  --no-sound          desativa o som\n"
        "  --debug             mostra informacoes de deteccao\n";
}

int main(int argc, char** argv) {
    Game::Config cfg;
    auto paraInt = [](const std::string& s, int padrao) -> int {
        try { return std::stoi(s); } catch (...) { return padrao; }
    };
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto prox = [&]() -> std::string {
            if (i + 1 < argc) return argv[++i];
            std::cerr << "faltou argumento para " << a << "\n";
            return "";
        };
        if (a == "--help" || a == "-h") { ajuda(); return 0; }
        if (a == "--diagnostico") cfg.diagnostico = true;
        else if (a == "--teclado") cfg.usarTeclado = true;
        else if (a == "--video") cfg.video = prox();
        else if (a == "--camera") cfg.indiceCamera = paraInt(prox(), 0);
        else if (a == "--assets") cfg.assetsDir = prox();
        else if (a == "--pratica") cfg.modo = 1;
        else if (a == "--palavra") cfg.modo = 2;
        else if (a == "--livre") cfg.modo = 3;
        else if (a == "--alvo") { std::string v = prox(); if (!v.empty()) cfg.alvo = v[0]; }
        else if (a == "--rodadas") cfg.rodadas = paraInt(prox(), 0);
        else if (a == "--headless") cfg.semTela = true;
        else if (a == "--no-sound" || a == "--sem-som") cfg.semSom = true;
        else if (a == "--debug") cfg.debug = true;
        else { ajuda(); return 2; }
    }

    Game game(cfg);
    return game.rodar();
}
