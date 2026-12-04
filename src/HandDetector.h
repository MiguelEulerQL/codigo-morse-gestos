// Detector de mão (punho fechado vs. mão aberta) usando o MediaPipe Hands
// (modelos ONNX do OpenCV Zoo, rodando via cv::dnn): detecta a palma e estima
// 21 pontos da mão de forma robusta, ignorando corpo/rosto/fundo.
#pragma once

#include <opencv2/opencv.hpp>
#include <opencv2/dnn.hpp>
#include <string>
#include <vector>

class HandDetector {
public:
    enum class Estado { NENHUMA, ABERTA, FECHADA };

    struct Info {
        bool detectou = false;
        Estado estado = Estado::NENHUMA;
        double areaPct = 0.0;    // % da area do quadro ocupada pela caixa da mao
        double confianca = 0.0;  // confianca do modelo
        cv::Rect bbox;           // caixa da mão na imagem
        cv::Point centro;
    };

    HandDetector() = default;

    // Carrega os modelos ONNX (palma + pose da mão) a partir do diretório de
    // assets. Retorna true se ambos carregaram.
    bool carregarModelos(const std::string& pastaAssets = "assets");
    bool modelosProntos() const;

    void configurar(int quadrosDebounce = 4);

    // Analisa o quadro (BGR) e devolve o estado atual da mão.
    Info atualizar(const cv::Mat& quadroBGR);

    Estado estado() const;
    bool temMao() const;
    const Info& info() const;

    // Desenha a caixa da mão + centro + texto de depuração.
    void desenharDebug(cv::Mat& quadro, bool espelhado) const;

    // Rastreador visual da mão (caixa + centro), colorido pelo estado.
    void desenharTracker(cv::Mat& quadro) const;

private:
    // Detecta a palma (caixa + 7 pontos) na imagem BGR. Retorna false se não achou.
    bool detectarPalma(const cv::Mat& bgr, cv::Rect& box,
                       std::vector<cv::Point2f>& marcos, float& conf);

    // Estima os 21 pontos da mão (no espaço recortado 224x224) a partir da palma.
    bool estimarMao(const cv::Mat& bgr, const cv::Rect& box,
                    const std::vector<cv::Point2f>& marcosPalma,
                    std::vector<cv::Point2f>& marcosMao, float& conf);

    // Conta dedos estendidos a partir dos 21 pontos (espaço recortado).
    int contarDedosEstendidos(const std::vector<cv::Point2f>& marcosMao) const;

    bool modelosCarregados_ = false;
    cv::dnn::Net redePalma_;
    cv::dnn::Net redeMao_;
    int quadrosDebounce_ = 4;
    Estado estado_ = Estado::NENHUMA;
    int votos_ = 0;
    Info info_;
};
