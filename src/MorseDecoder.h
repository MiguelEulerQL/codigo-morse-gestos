// Codigo Morse + VacaLouca
// Decodificador Morse: converte pontos/tracos em letras (puro C++, sem OpenCV).
#pragma once

#include <map>
#include <string>
#include <vector>

class MorseDecoder {
public:
    enum Simbolo { PONTO, TRACO };

    MorseDecoder() = default;

    // Reinicia o buffer de simbolos atual.
    void resetar();

    // Adiciona um simbolo ao buffer.
    void adicionarPonto();
    void adicionarTraco();

    bool vazio() const;
    std::size_t tamanho() const;
    std::vector<Simbolo> buffer() const;

    // Buffer no formato texto: "." e "-" (ex.: ".-")
    std::string bufferTexto() const;

    // Decodifica o buffer atual em uma letra/digito.
    // Retorna '\0' se a sequencia nao existir na tabela Morse.
    char decodificarBuffer() const;

    // Decodifica uma sequencia textual (ex.: ".-" -> 'A').
    static char decodificar(const std::string& codigo);

    // Codigo Morse de uma letra/digito (ex.: 'A' -> ".-").
    static std::string codigoDe(char letra);

    // Verifica se a sequencia e um prefixo valido de algum codigo Morse
    // (util para avisar o jogador de que o sinal atual ainda pode virar algo).
    static bool prefixoValido(const std::string& codigo);

    // Sorteia uma letra de A a Z para praticar.
    static char letraAleatoria();

    // Tabela completa: codigo -> letra.
    static const std::map<std::string, char>& tabela();

private:
    std::vector<Simbolo> buffer_;
};
