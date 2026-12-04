#include "CoinRain.h"

#include <algorithm>
#include <cstdlib>
#include <cmath>
#include "Imagem.h"

#include "Overlay.h"

bool CoinRain::carregar(const std::string& caminhoPng) {
    if (caminhoPng.empty()) return false;
    img_ = lerPng(std::filesystem::u8path(caminhoPng));
    tem_ = !img_.empty();
    return tem_;
}

bool CoinRain::tem() const { return tem_; }

bool CoinRain::ativa() const { return !moedas_.empty(); }

void CoinRain::explodir(const cv::Point& origem, int quantidade) {
    if (!tem_) return;
    for (int i = 0; i < quantidade; ++i) {
        Moeda m;
        m.pos = cv::Point2d(origem.x, origem.y);
        double ang = (3.14159 * (0.15 + 0.7 * (std::rand() % 1000) / 1000.0));
        double vel = 220.0 + (std::rand() % 300);
        m.vel = cv::Point2d(std::cos(ang) * vel, -std::sin(ang) * vel - 120.0);
        m.giro = ((std::rand() % 200) - 100) / 40.0;
        m.vida = 0.9 + (std::rand() % 40) / 100.0;
        m.escala = 0.5 + (std::rand() % 60) / 100.0;
        moedas_.push_back(m);
    }
}

void CoinRain::atualizar(double dt) {
    for (auto& m : moedas_) {
        m.vel.y += 900.0 * dt;  // gravidade
        m.pos += m.vel * dt;
        m.angulo += m.giro * dt;
        m.idade += dt;
    }
    moedas_.erase(std::remove_if(moedas_.begin(), moedas_.end(),
                                 [](const Moeda& m) { return m.idade > m.vida; }),
                  moedas_.end());
}

void CoinRain::desenhar(cv::Mat& quadro) {
    if (!tem_ || moedas_.empty()) return;
    const int lado = std::max(12, static_cast<int>(std::min(quadro.rows / 720.0, quadro.cols / 960.0) * 48));
    if (sprite_.rows != lado) cv::resize(img_, sprite_, {lado, lado}, 0, 0, cv::INTER_AREA);
    for (const auto& m : moedas_) {
        cv::Mat rot;
        cv::Mat rotMat = cv::getRotationMatrix2D(cv::Point2f(sprite_.cols / 2.0f, sprite_.rows / 2.0f),
                                                 m.angulo * 180.0 / 3.14159, m.escala);
        cv::warpAffine(sprite_, rot, rotMat, sprite_.size(),
                       cv::INTER_LINEAR, cv::BORDER_CONSTANT, cv::Scalar(0, 0, 0, 0));
        sobrepor(quadro, rot, static_cast<int>(m.pos.x - rot.cols / 2.0),
                 static_cast<int>(m.pos.y - rot.rows / 2.0));
    }
}

void CoinRain::limpar() { moedas_.clear(); }
