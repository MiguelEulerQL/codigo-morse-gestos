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
    cv::Rect alvo(x, y, img.cols, img.rows);
    cv::Rect recorte = alvo & cv::Rect(0, 0, quadro.cols, quadro.rows);
    if (recorte.width <= 0 || recorte.height <= 0) return;

    cv::Mat pedaco = img(cv::Rect(recorte.x - x, recorte.y - y, recorte.width, recorte.height));

    cv::Mat destino = quadro(recorte);
    if (pedaco.type() == CV_8UC3) {
        pedaco.copyTo(destino);
        return;
    }
    if (pedaco.type() != CV_8UC4) return;
    for (int linha = 0; linha < recorte.height; ++linha) {
        const auto* src = pedaco.ptr<cv::Vec4b>(linha);
        auto* dst = destino.ptr<cv::Vec3b>(linha);
        for (int col = 0; col < recorte.width; ++col) {
            const int a = src[col][3];
            if (a == 0) continue;
            for (int c = 0; c < 3; ++c)
                dst[col][c] = static_cast<uchar>((src[col][c] * a + dst[col][c] * (255 - a) + 127) / 255);
        }
    }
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
