#include "LetterCards.h"

#include <cctype>
#include <filesystem>
#include <vector>

#ifdef __linux__
#include <unistd.h>
#endif

#include "MorseDecoder.h"

namespace fs = std::filesystem;

std::string LetterCards::diretorioPadrao() {
    std::vector<std::string> candidatos = {"assets", "../assets", "../../assets"};

    // Também procura relativo ao executável.
#ifdef __linux__
    char buf[4096];
    ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = '\0';
        fs::path base = fs::path(buf).parent_path();
        candidatos.push_back((base / "assets").string());
        candidatos.push_back((base / "../assets").string());
        candidatos.push_back((base / "../share/codigo_morse/assets").string());
    }
#endif

    for (const auto& c : candidatos) {
        fs::path probe = fs::path(c) / "letras" / "letra_A.png";
        if (fs::exists(probe)) return fs::path(c).string();
    }
    return "";
}

bool LetterCards::carregar(const std::string& dirAssets) {
    dir_ = dirAssets;
    cache_.clear();
    if (dir_.empty()) return false;
    return fs::exists(fs::path(dir_) / "letras" / "letra_A.png");
}

bool LetterCards::tem() const { return !dir_.empty(); }

std::string LetterCards::codigo(char c) const { return MorseDecoder::codigoDe(c); }

cv::Mat LetterCards::carta(char c) const {
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    auto it = cache_.find(c);
    if (it != cache_.end()) return it->second;

    if (dir_.empty()) return cv::Mat();
    std::string nome = std::string("letra_") + c + ".png";
    cv::Mat img = cv::imread((fs::path(dir_) / "letras" / nome).string(), cv::IMREAD_UNCHANGED);
    cache_[c] = img;
    return img;
}
