// Sobrepõe uma imagem RGBA (fundo transparente) sobre um quadro BGR.
#pragma once

#include <opencv2/opencv.hpp>
#include <vector>

inline void sobrepor(cv::Mat& quadro, const cv::Mat& png, int x, int y, double escala = 1.0) {
    if (quadro.empty() || png.empty()) return;
    cv::Mat img = png;
    if (escala != 1.0) {
        cv::resize(png, img, cv::Size(), escala, escala, cv::INTER_AREA);
    }
    if (img.channels() == 3) {
        cv::cvtColor(img, img, cv::COLOR_BGR2BGRA);
    }
    if (img.channels() != 4) return;

    cv::Rect alvo(x, y, img.cols, img.rows);
    cv::Rect recorte = alvo & cv::Rect(0, 0, quadro.cols, quadro.rows);
    if (recorte.width <= 0 || recorte.height <= 0) return;

    cv::Mat pedaco = img(cv::Rect(recorte.x - x, recorte.y - y, recorte.width, recorte.height));

    std::vector<cv::Mat> canais;
    cv::split(pedaco, canais);  // BGRA
    cv::Mat fg;
    cv::merge(std::vector<cv::Mat>{canais[0], canais[1], canais[2]}, fg);

    cv::Mat alpha;
    canais[3].convertTo(alpha, CV_32F, 1.0 / 255.0);
    cv::Mat a3;
    cv::merge(std::vector<cv::Mat>{alpha, alpha, alpha}, a3);

    cv::Mat fundo = quadro(recorte).clone();
    cv::Mat fgF, fundoF;
    fg.convertTo(fgF, CV_32F);
    fundo.convertTo(fundoF, CV_32F);

    cv::Mat saida = fgF.mul(a3) + fundoF.mul(cv::Scalar::all(1.0) - a3);
    saida.convertTo(quadro(recorte), CV_8U);
}

// Desenha um retângulo translúcido com recorte seguro (nunca sai do quadro).
inline void retanguloTranslucido(cv::Mat& quadro, cv::Rect r, cv::Scalar cor, double alfa) {
    if (quadro.empty()) return;
    if (alfa < 0.0) alfa = 0.0;
    if (alfa > 1.0) alfa = 1.0;
    r = r & cv::Rect(0, 0, quadro.cols, quadro.rows);
    if (r.width <= 0 || r.height <= 0) return;
    cv::Mat camada(r.height, r.width, CV_8UC3, cor);
    cv::Mat roi = quadro(r);
    cv::addWeighted(camada, alfa, roi, 1.0 - alfa, 0.0, roi);
}
