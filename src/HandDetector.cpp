#include "HandDetector.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>

#ifdef __linux__
#include <unistd.h>
#endif

#include "Anchors.h"

namespace {
const double PI = 3.14159265358979323846;

struct Box {
    float x1, y1, x2, y2;
};

inline double dist2d(const cv::Point2f& a, const cv::Point2f& b) {
    const double dx = a.x - b.x, dy = a.y - b.y;
    return std::sqrt(dx * dx + dy * dy);
}

// Monta um blob NHWC (1 x S x S x 3) em RGB, normalizado [0,1] — o formato que
// os modelos MediaPipe (convertidos de TFLite) esperam.
cv::Mat blobNHWC(const cv::Mat& bgr, int S) {
    cv::Mat rgb;
    cv::cvtColor(bgr, rgb, cv::COLOR_BGR2RGB);
    cv::Mat f;
    rgb.convertTo(f, CV_32F, 1.0 / 255.0);
    const int sz[4] = {1, S, S, 3};
    cv::Mat blob(4, sz, CV_32F);
    float* dst = blob.ptr<float>();
    for (int y = 0; y < S; ++y) {
        const cv::Vec3f* row = f.ptr<cv::Vec3f>(y);
        float* drow = dst + static_cast<std::size_t>(y) * S * 3;
        for (int x = 0; x < S; ++x) {
            drow[x * 3 + 0] = row[x][0];
            drow[x * 3 + 1] = row[x][1];
            drow[x * 3 + 2] = row[x][2];
        }
    }
    return blob;
}

// Recorta e aplica padding (fiel ao MediaPipe). "shiftVec" desloca a caixa
// (proporcional a largura/altura), "enlarge" amplia a caixa ao redor do centro.
cv::Mat cropAndPad(const cv::Mat& img, const Box& boxIn, const cv::Point2f& shiftVec,
                   float enlarge, bool forRotation, Box& boxOut, cv::Point2f& bias) {
    const float w0 = boxIn.x2 - boxIn.x1;
    const float h0 = boxIn.y2 - boxIn.y1;
    const float sx = shiftVec.x * w0;
    const float sy = shiftVec.y * h0;
    float bx1 = boxIn.x1 + sx, by1 = boxIn.y1 + sy;
    float bx2 = boxIn.x2 + sx, by2 = boxIn.y2 + sy;

    const float cx = (bx1 + bx2) / 2.0f;
    const float cy = (by1 + by2) / 2.0f;
    const float w = bx2 - bx1, h = by2 - by1;
    const float halfW = w * enlarge / 2.0f;
    const float halfH = h * enlarge / 2.0f;

    const float nx1 = std::max(0.0f, cx - halfW);
    const float ny1 = std::max(0.0f, cy - halfH);
    const float nx2 = std::min(static_cast<float>(img.cols), cx + halfW);
    const float ny2 = std::min(static_cast<float>(img.rows), cy + halfH);
    if (nx2 <= nx1 + 1.0f || ny2 <= ny1 + 1.0f) return cv::Mat();

    const cv::Rect r(static_cast<int>(nx1), static_cast<int>(ny1),
                     static_cast<int>(nx2 - nx1), static_cast<int>(ny2 - ny1));
    cv::Mat crop = img(r).clone();
    boxOut = Box{nx1, ny1, nx2, ny2};

    const int side = forRotation
                         ? static_cast<int>(std::sqrt(static_cast<float>(
                               crop.rows * crop.rows + crop.cols * crop.cols)))
                         : std::max(crop.rows, crop.cols);
    const int padH = std::max(0, side - crop.rows);
    const int padW = std::max(0, side - crop.cols);
    const int left = padW / 2, top = padH / 2;
    cv::copyMakeBorder(crop, crop, top, padH - top, left, padW - left,
                       cv::BORDER_CONSTANT, cv::Scalar(0, 0, 0));
    bias = cv::Point2f(nx1 - left, ny1 - top);
    return crop;
}
}  // namespace

void HandDetector::configurar(int quadrosDebounce) {
    quadrosDebounce_ = quadrosDebounce;
}

bool HandDetector::modelosProntos() const { return modelosCarregados_; }

bool HandDetector::carregarModelos(const std::string& pastaAssets) {
    std::vector<std::string> dirs;
    if (!pastaAssets.empty()) dirs.push_back(pastaAssets);
    dirs.push_back("assets");
    dirs.push_back("../assets");
#ifdef __linux__
    char buf[4096];
    ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = '\0';
        std::filesystem::path base = std::filesystem::path(buf).parent_path();
        dirs.push_back((base / "assets").string());
        dirs.push_back((base / "../assets").string());
    }
#endif

    for (const auto& d : dirs) {
        std::filesystem::path base(d);
        cv::dnn::Net p = cv::dnn::readNet(
            (base / "models" / "palm_detection_mediapipe_2023feb.onnx").string());
        cv::dnn::Net m = cv::dnn::readNet(
            (base / "models" / "handpose_estimation_mediapipe_2023feb.onnx").string());
        if (!p.empty() && !m.empty()) {
            redePalma_ = p;
            redeMao_ = m;
            modelosCarregados_ = true;
            return true;
        }
    }
    return false;
}

HandDetector::Estado HandDetector::estado() const { return estado_; }

bool HandDetector::temMao() const { return info_.detectou; }

const HandDetector::Info& HandDetector::info() const { return info_; }

bool HandDetector::detectarPalma(const cv::Mat& bgr, cv::Rect& box,
                                 std::vector<cv::Point2f>& marcos, float& conf) {
    const int inSize = 192;
    const int h = bgr.rows, w = bgr.cols;
    if (h <= 0 || w <= 0) return false;

    // Letterbox 192x192 mantendo proporção, BGR->RGB, /255, NCHW.
    const float ratio = std::min(static_cast<float>(inSize) / h, static_cast<float>(inSize) / w);
    const int rw = static_cast<int>(w * ratio), rh = static_cast<int>(h * ratio);
    cv::Mat resized;
    cv::resize(bgr, resized, cv::Size(rw, rh));
    const int padW = inSize - rw, padH = inSize - rh;
    const int left = padW / 2, top = padH / 2;
    cv::Mat padded;
    cv::copyMakeBorder(resized, padded, top, padH - top, left, padW - left,
                       cv::BORDER_CONSTANT, cv::Scalar(0, 0, 0));
    cv::Mat blob = blobNHWC(padded, inSize);
    redePalma_.setInput(blob);
    std::vector<cv::Mat> outs;
    redePalma_.forward(outs, redePalma_.getUnconnectedOutLayersNames());
    if (outs.size() < 2) return false;

    cv::Mat& delta = outs[0];      // 1 x 2016 x 18
    cv::Mat& scoreRaw = outs[1];   // 1 x 2016 x 1
    const int N = 2016;
    const float scale = static_cast<float>(std::max(w, h));
    const float biasX = left / ratio;  // bias em escala original
    const float biasY = top / ratio;

    std::vector<cv::Rect> boxes;
    std::vector<float> scores;
    std::vector<std::array<float, 14>> lms;

    for (int i = 0; i < N; ++i) {
        const float s = scoreRaw.at<float>(0, i, 0);
        const float score = 1.0f / (1.0f + std::exp(-s));  // sigmoide
        if (score < 0.5f) continue;

        const float* d = delta.ptr<float>(0, i);
        const float cx = (d[0] / inSize + PALM_ANCHORS[i][0]) * scale - biasX;
        const float cy = (d[1] / inSize + PALM_ANCHORS[i][1]) * scale - biasY;
        const float bw = (d[2] / inSize) * scale;
        const float bh = (d[3] / inSize) * scale;
        boxes.push_back(cv::Rect(static_cast<int>(cx - bw / 2), static_cast<int>(cy - bh / 2),
                                 static_cast<int>(bw), static_cast<int>(bh)));
        scores.push_back(score);
        std::array<float, 14> lm;
        for (int k = 0; k < 14; k += 2) {
            lm[k] = (d[4 + k] / inSize + PALM_ANCHORS[i][0]) * scale - biasX;
            lm[k + 1] = (d[4 + k + 1] / inSize + PALM_ANCHORS[i][1]) * scale - biasY;
        }
        lms.push_back(lm);
    }
    if (boxes.empty()) return false;

    std::vector<int> keep;
    cv::dnn::NMSBoxes(boxes, scores, 0.5f, 0.3f, keep, 1.0f, 5000);
    if (keep.empty()) return false;

    // Melhor detecção (maior score entre as sobreviventes do NMS).
    int best = keep[0];
    float bestScore = scores[keep[0]];
    for (int k : keep) {
        if (scores[k] > bestScore) { bestScore = scores[k]; best = k; }
    }
    box = boxes[best];
    conf = bestScore;
    marcos.clear();
    for (int k = 0; k < 14; k += 2) marcos.push_back(cv::Point2f(lms[best][k], lms[best][k + 1]));
    return true;
}

bool HandDetector::estimarMao(const cv::Mat& bgr, const cv::Rect& box,
                              const std::vector<cv::Point2f>& marcosPalma,
                              std::vector<cv::Point2f>& marcosMao, float& conf) {
    if (marcosPalma.size() < 7) return false;
    const Box palmBox{static_cast<float>(box.x), static_cast<float>(box.y),
                      static_cast<float>(box.x + box.width),
                      static_cast<float>(box.y + box.height)};

    // 1) Recorta + pad (pré-rotação).
    Box box1;
    cv::Point2f bias1;
    cv::Mat img = cropAndPad(bgr, palmBox, cv::Point2f(0, 0), 4.0f, true, box1, bias1);
    if (img.empty()) return false;

    // 2) Ângulo de rotação (pulso -> base do dedo médio fica na vertical).
    const cv::Point2f p1 = marcosPalma[0] - bias1;  // pulso
    const cv::Point2f p2 = marcosPalma[2] - bias1;  // base do dedo médio
    double rad = PI / 2.0 - std::atan2(-(p2.y - p1.y), p2.x - p1.x);
    rad = rad - 2.0 * PI * std::floor((rad + PI) / (2.0 * PI));
    const double angle = rad * 180.0 / PI;

    const cv::Point2f centro((box1.x1 + box1.x2) / 2.0f - bias1.x,
                             (box1.y1 + box1.y2) / 2.0f - bias1.y);
    const cv::Mat rotM = cv::getRotationMatrix2D(centro, angle, 1.0);
    cv::Mat rotacionada;
    cv::warpAffine(img, rotacionada, rotM, img.size());

    // 3) Caixa dos 7 pontos rotacionados.
    float minx = 1e9f, miny = 1e9f, maxx = -1e9f, maxy = -1e9f;
    for (int i = 0; i < 7; ++i) {
        const cv::Point2f p = marcosPalma[i] - bias1;
        const float x = static_cast<float>(rotM.at<double>(0, 0) * p.x +
                                           rotM.at<double>(0, 1) * p.y + rotM.at<double>(0, 2));
        const float y = static_cast<float>(rotM.at<double>(1, 0) * p.x +
                                           rotM.at<double>(1, 1) * p.y + rotM.at<double>(1, 2));
        minx = std::min(minx, x); maxx = std::max(maxx, x);
        miny = std::min(miny, y); maxy = std::max(maxy, y);
    }
    const Box rotBox{minx, miny, maxx, maxy};

    // 4) Recorta + pad (pós-rotação) e redimensiona para 224x224.
    Box box2;
    cv::Point2f bias2;
    cv::Mat crop = cropAndPad(rotacionada, rotBox, cv::Point2f(0, -0.4f), 3.0f, false, box2, bias2);
    if (crop.empty()) return false;
    cv::resize(crop, crop, cv::Size(224, 224), 0, 0, cv::INTER_AREA);
    cv::Mat blob = blobNHWC(crop, 224);
    redeMao_.setInput(blob);
    std::vector<cv::Mat> outs;
    redeMao_.forward(outs, redeMao_.getUnconnectedOutLayersNames());
    if (outs.size() < 4) return false;

    conf = outs[1].at<float>(0, 0);
    if (conf < 0.5f) return false;

    marcosMao.clear();
    for (int i = 0; i < 21; ++i) {
        marcosMao.push_back(cv::Point2f(outs[0].at<float>(0, i * 3 + 0),
                                        outs[0].at<float>(0, i * 3 + 1)));
    }
    return true;
}

int HandDetector::contarDedosEstendidos(const std::vector<cv::Point2f>& m) const {
    if (m.size() < 21) return 0;
    const cv::Point2f& pulso = m[0];
    const int mcps[4] = {5, 9, 13, 17};  // indicador, médio, anelar, mínimo
    const int tips[4] = {8, 12, 16, 20};
    int estendidos = 0;
    for (int i = 0; i < 4; ++i) {
        const double dTip = dist2d(m[tips[i]], pulso);
        const double dMcp = dist2d(m[mcps[i]], pulso);
        if (dTip > dMcp * 1.15) ++estendidos;
    }
    return estendidos;
}

HandDetector::Info HandDetector::atualizar(const cv::Mat& quadroBGR) {
    info_ = Info{};
    if (quadroBGR.empty() || !modelosCarregados_) {
        estado_ = Estado::NENHUMA;
        votos_ = 0;
        info_.estado = estado_;
        return info_;
    }

    cv::Rect box;
    std::vector<cv::Point2f> marcosPalma;
    float confPalma = 0.0f;
    if (!detectarPalma(quadroBGR, box, marcosPalma, confPalma)) {
        info_.detectou = false;
        if (estado_ != Estado::NENHUMA) {
            if (++votos_ >= quadrosDebounce_ * 2) { estado_ = Estado::NENHUMA; votos_ = 0; }
        }
        info_.estado = estado_;
        return info_;
    }
    std::vector<cv::Point2f> marcosMao;
    float confMao = 0.0f;
    Estado candidato = Estado::ABERTA;
    if (estimarMao(quadroBGR, box, marcosPalma, marcosMao, confMao)) {
        const int dedos = contarDedosEstendidos(marcosMao);
        candidato = (dedos >= 3) ? Estado::ABERTA : Estado::FECHADA;
    }

    // Caixa da mão = palma alargada (~2.6x), em coordenadas originais.
    const int cx = box.x + box.width / 2;
    const int cy = box.y + box.height / 2;
    const int bw = static_cast<int>(box.width * 2.6f);
    const int bh = static_cast<int>(box.height * 2.6f);
    info_.bbox = (cv::Rect(cx - bw / 2, cy - bh / 2, bw, bh)) &
                 cv::Rect(0, 0, quadroBGR.cols, quadroBGR.rows);
    info_.centro = cv::Point(cx, cy);
    info_.detectou = true;
    info_.confianca = confMao;
    info_.areaPct = static_cast<double>(info_.bbox.width) * info_.bbox.height /
                    (quadroBGR.cols * quadroBGR.rows) * 100.0;

    if (candidato == estado_) {
        votos_ = 0;
    } else if (++votos_ >= quadrosDebounce_) {
        estado_ = candidato;
        votos_ = 0;
    }
    info_.estado = estado_;
    return info_;
}

void HandDetector::desenharDebug(cv::Mat& quadro, bool espelhado) const {
    if (!info_.detectou) return;
    desenharTracker(quadro);
    char txt[128];
    std::snprintf(txt, sizeof(txt), "MediaPipe conf=%.2f %s", info_.confianca,
                  espelhado ? "espelho" : "");
    cv::putText(quadro, txt, cv::Point(10, 24), cv::FONT_HERSHEY_SIMPLEX, 0.55,
                cv::Scalar(255, 255, 255), 1);
}

void HandDetector::desenharTracker(cv::Mat& quadro) const {
    if (quadro.empty() || !info_.detectou) return;
    cv::Scalar cor = cv::Scalar(0, 255, 120);  // verde = aberta
    if (info_.estado == Estado::FECHADA) cor = cv::Scalar(0, 215, 255);  // ciano = fechada
    cv::rectangle(quadro, info_.bbox, cor, 3);
    cv::drawMarker(quadro, info_.centro, cor, cv::MARKER_CROSS, 22, 3);
}
