#include "LetterCards.h"

#include <cctype>
#include <filesystem>
#include <vector>

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#elif defined(__linux__)
#include <unistd.h>
#endif

#include "MorseDecoder.h"
#include "Imagem.h"

namespace fs = std::filesystem;

std::string LetterCards::diretorioPadrao() {
    fs::path executavel;
    std::error_code ec;
#ifdef _WIN32
    std::vector<wchar_t> buf(512);
    for (;;) {
        const DWORD n = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
        if (n == 0) break;
        if (n < buf.size()) {
            executavel = std::wstring(buf.data(), n);
            break;
        }
        buf.resize(buf.size() * 2);
    }
#elif defined(__APPLE__)
    uint32_t tamanho = 0;
    _NSGetExecutablePath(nullptr, &tamanho);
    std::vector<char> buf(tamanho);
    if (_NSGetExecutablePath(buf.data(), &tamanho) == 0)
        executavel = fs::weakly_canonical(buf.data(), ec);
#elif defined(__linux__)
    executavel = fs::read_symlink("/proc/self/exe", ec);
#endif
    std::vector<fs::path> candidatos;
    if (!executavel.empty()) {
        const auto base = executavel.parent_path();
        candidatos = {base / "assets", base / "../assets", base / "../share/codigo_morse/assets"};
    }
    for (const char* dir : {"assets", "../assets", "../../assets"}) candidatos.emplace_back(dir);
    for (const auto& dir : candidatos) {
        if (fs::is_directory(dir / "models", ec) || fs::is_regular_file(dir / "letras/letra_A.png", ec))
            return dir.u8string();
    }
    return "";
}

bool LetterCards::carregar(const std::string& dirAssets) {
    dir_ = dirAssets;
    cache_.clear();
    if (dir_.empty()) return false;
    return fs::exists(fs::u8path(dir_) / "letras" / "letra_A.png");
}

bool LetterCards::tem() const { return !dir_.empty(); }

std::string LetterCards::codigo(char c) const { return MorseDecoder::codigoDe(c); }

cv::Mat LetterCards::carta(char c) const {
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    auto it = cache_.find(c);
    if (it != cache_.end()) return it->second;

    if (dir_.empty()) return cv::Mat();
    std::string nome = std::string("letra_") + c + ".png";
    cv::Mat img = lerPng(fs::u8path(dir_) / "letras" / nome);
    cache_[c] = img;
    return img;
}
