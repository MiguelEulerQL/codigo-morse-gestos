// O OpenCV recebe os bytes do PNG para aceitar também caminhos Unicode no Windows.
#pragma once
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>
#include <opencv2/imgcodecs.hpp>

inline cv::Mat lerPng(const std::filesystem::path& caminho) {
    std::ifstream arquivo(caminho, std::ios::binary);
    if (!arquivo) return {};
    std::vector<unsigned char> bytes{std::istreambuf_iterator<char>(arquivo), {}};
    return bytes.empty() ? cv::Mat{} : cv::imdecode(bytes, cv::IMREAD_UNCHANGED);
}
