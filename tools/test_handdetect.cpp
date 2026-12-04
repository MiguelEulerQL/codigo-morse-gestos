// Diagnóstico do detector MediaPipe.
// Uso: test_handdetect <imagem-ou-video> [diretorio-de-assets]
#include "HandDetector.h"
#include <cstdio>
#include <string>
int main(int argc, char** argv) {
    if (argc < 2) {
        printf("Uso: %s <imagem-da-mao.jpg> [assets]\n", argv[0]);
        return 2;
    }
    const char* entrada = argv[1];
    const char* assets  = argc>2 ? argv[2] : "assets";
    HandDetector d;
    printf("modelos=%d\n", (int)d.carregarModelos(assets));
    cv::Mat m = cv::imread(entrada);
    if (m.empty()) { printf("nao abriu imagem: %s\n", entrada); return 2; }
    printf("imagem %dx%d\n", m.cols, m.rows);
    for (int f=0; f<8; ++f) {
        auto info = d.atualizar(m);
        printf("f=%d detectou=%d estado=%d conf=%.3f area=%.1f%% bbox=%d,%d %dx%d\n",
               f, (int)info.detectou, (int)info.estado, info.confianca, info.areaPct,
               info.bbox.x, info.bbox.y, info.bbox.width, info.bbox.height);
    }
    return 0;
}
