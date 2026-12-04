#include "SoundPlayer.h"

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>

#include "WavGenerator.h"
#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
#endif

SoundPlayer::SoundPlayer() : habilitado_(false) {}

SoundPlayer::SoundPlayer(bool habilitado) : habilitado_(habilitado) {
    if (!habilitado_) return;
    comando_ = detectarPlayer();
    if (habilitado_ && !comando_.empty()) garantirArquivos();
}

std::string SoundPlayer::detectarPlayer() {
#ifdef _WIN32
    return "PlaySound";
#else
    // command -v retorna 0 se o programa existe no PATH.
    const char* candidatos[] = {"afplay", "aplay", "paplay", "ffplay"};
    for (const char* c : candidatos) {
        std::string cmd = std::string("command -v ") + c + " >/dev/null 2>&1";
        if (std::system(cmd.c_str()) == 0) {
            std::string base = c;
            if (base == "ffplay")
                return "ffplay -nodisp -autoexit -loglevel quiet";
            return base == "aplay" ? "aplay -q" : base;
        }
    }
    return "";
#endif
}

void SoundPlayer::garantirArquivos() {
    namespace fs = std::filesystem;
    try {
        dir_ = (fs::temp_directory_path() / "codigo_morse").u8string();
        fs::create_directories(fs::u8path(dir_));
    } catch (const std::exception&) {
        comando_.clear();  // sem diretório temporário -> desativa o som
        return;
    }

    ponto_   = dir_ + "/ponto.wav";
    traco_   = dir_ + "/traco.wav";
    acerto_  = dir_ + "/acerto.wav";
    erro_    = dir_ + "/erro.wav";
    recorde_ = dir_ + "/recorde.wav";

    if (!fs::exists(fs::u8path(ponto_)))
        WavGenerator::gerarTom(ponto_, 880.0, 70, 0.5);
    if (!fs::exists(fs::u8path(traco_)))
        WavGenerator::gerarTom(traco_, 660.0, 200, 0.5);
    if (!fs::exists(fs::u8path(acerto_)))
        WavGenerator::gerarMelodia(acerto_, {{659.0, 90}, {784.0, 90}, {1047.0, 150}}, 0.55);
    if (!fs::exists(fs::u8path(erro_)))
        WavGenerator::gerarTom(erro_, 180.0, 350, 0.5, /*quadrado=*/true);
    if (!fs::exists(fs::u8path(recorde_)))
        WavGenerator::gerarMelodia(recorde_,
                                   {{523.0, 110}, {659.0, 110}, {784.0, 110}, {1047.0, 230}},
                                   0.6);
}

bool SoundPlayer::disponivel() const { return habilitado_ && !comando_.empty(); }

void SoundPlayer::tocarArquivo(const std::string& caminho) {
    if (!disponivel() || caminho.empty()) return;
#ifdef _WIN32
    PlaySoundW(std::filesystem::u8path(caminho).c_str(), nullptr,
               SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
#else
    std::string argumento = "'";
    for (char c : caminho) {
        if (c == '\'') argumento += "'\\''";
        else argumento += c;
    }
    std::system((comando_ + " " + argumento + "' >/dev/null 2>&1 &").c_str());
#endif
}

void SoundPlayer::tocarPonto()   { tocarArquivo(ponto_); }
void SoundPlayer::tocarTraco()   { tocarArquivo(traco_); }
void SoundPlayer::tocarAcerto()  { tocarArquivo(acerto_); }
void SoundPlayer::tocarErro()    { tocarArquivo(erro_); }
void SoundPlayer::tocarRecorde() { tocarArquivo(recorde_); }
