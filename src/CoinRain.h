// Chuva de moedas (partículas) exibida quando o jogador acerta.
#pragma once

#include <opencv2/opencv.hpp>
#include <vector>

class CoinRain {
public:
    bool carregar(const std::string& caminhoPng);
    bool tem() const;

    // Solta "quantidade" moedas a partir de "origem".
    void explodir(const cv::Point& origem, int quantidade = 12);

    void limpar();
    void atualizar(double dt);
    void desenhar(cv::Mat& quadro);
    bool ativa() const;

private:
    struct Moeda {
        cv::Point2d pos, vel;
        double angulo = 0.0, giro = 0.0;
        double idade = 0.0, vida = 1.0;
        double escala = 1.0;
    };
    std::vector<Moeda> moedas_;
    cv::Mat img_, sprite_;
    bool tem_ = false;
};
