#include "MorseDecoder.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

const std::map<std::string, char>& MorseDecoder::tabela() {
    static const std::map<std::string, char> t = {
        {".-", 'A'},    {"-...", 'B'},  {"-.-.", 'C'},  {"-..", 'D'},
        {".", 'E'},     {"..-.", 'F'},  {"--.", 'G'},   {"....", 'H'},
        {"..", 'I'},    {".---", 'J'},  {"-.-", 'K'},   {".-..", 'L'},
        {"--", 'M'},    {"-.", 'N'},    {"---", 'O'},   {".--.", 'P'},
        {"--.-", 'Q'},  {".-.", 'R'},   {"...", 'S'},   {"-", 'T'},
        {"..-", 'U'},   {"...-", 'V'},  {".--", 'W'},   {"-..-", 'X'},
        {"-.--", 'Y'},  {"--..", 'Z'},
        {"-----", '0'}, {".----", '1'}, {"..---", '2'}, {"...--", '3'},
        {"....-", '4'}, {".....", '5'}, {"-....", '6'}, {"--...", '7'},
        {"---..", '8'}, {"----.", '9'},
    };
    return t;
}

void MorseDecoder::resetar() { buffer_.clear(); }

void MorseDecoder::adicionarPonto() { buffer_.push_back(PONTO); }

void MorseDecoder::adicionarTraco() { buffer_.push_back(TRACO); }

bool MorseDecoder::vazio() const { return buffer_.empty(); }

std::size_t MorseDecoder::tamanho() const { return buffer_.size(); }

std::vector<MorseDecoder::Simbolo> MorseDecoder::buffer() const { return buffer_; }

std::string MorseDecoder::bufferTexto() const {
    std::string s;
    s.reserve(buffer_.size());
    for (Simbolo sim : buffer_) s += (sim == PONTO) ? '.' : '-';
    return s;
}

char MorseDecoder::decodificarBuffer() const {
    return decodificar(bufferTexto());
}

char MorseDecoder::decodificar(const std::string& codigo) {
    auto it = tabela().find(codigo);
    return (it == tabela().end()) ? '\0' : it->second;
}

std::string MorseDecoder::codigoDe(char letra) {
    letra = static_cast<char>(std::toupper(static_cast<unsigned char>(letra)));
    for (const auto& par : tabela()) {
        if (par.second == letra) return par.first;
    }
    return "";
}

bool MorseDecoder::prefixoValido(const std::string& codigo) {
    for (const auto& par : tabela()) {
        if (par.first.size() >= codigo.size() &&
            par.first.compare(0, codigo.size(), codigo) == 0) {
            return true;
        }
    }
    return false;
}

char MorseDecoder::letraAleatoria() {
    return static_cast<char>('A' + (std::rand() % 26));
}
