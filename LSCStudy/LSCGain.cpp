#pragma once
#include <iostream>
#include <fstream>
#include "LSCGain.h"
#include <algorithm>
// =============================================================================
// 2. LSC 校正核心类（保持不变，仅优化注释）
// =============================================================================

/**
 * @brief 基于网格的镜头阴影校正（LSC）类
 *        使用 17x13 增益网格，支持 RGGB 拜耳阵列四个通道独立校正
 */
LSCGridCorrection::LSCGridCorrection(int w, int h, int gc, int gr)
    : width_(w), height_(h), grid_cols_(gc), grid_rows_(gr) {
    step_x_ = static_cast<float>(width_ - 1) / (grid_cols_ - 1);
    step_y_ = static_cast<float>(height_ - 1) / (grid_rows_ - 1);
    for (int i = 0; i < 4; ++i)
        gains_[i].assign(grid_rows_ * grid_cols_, 1.0f);
}
// 设置指定通道的增益表（必须与网格尺寸匹配）
void LSCGridCorrection::setGainTable(int ch, const std::vector<float>& g) {

    if (g.size() == gains_[ch].size())
    {
        gains_[ch] = g;
    }

}

void LSCGridCorrection::correctImage(const std::vector<uint16_t>& in, std::vector<uint16_t>& out) {
    for (int y = 0; y < height_; ++y) {
        for (int x = 0; x < width_; ++x) {
            int ch = (y & 1) ? ((x & 1) ? 3 : 2) : ((x & 1) ? 1 : 0);
            float gain = interpolateGain(x, y, ch);
            out[y * width_ + x] = static_cast<uint16_t>(
                std::min(in[y * width_ + x] * gain, 65535.0f));
        }
    }
}

float LSCGridCorrection::getGainAtPixel(int x, int y, int ch) const {
    return interpolateGain(x, y, ch);
}

float LSCGridCorrection::interpolateGain(int x, int y, int ch) const {
    float fx = x / step_x_;
    float fy = y / step_y_;

    int gx0 = std::max(0, std::min(static_cast<int>(fx), grid_cols_ - 1));
    int gx1 = std::min(gx0 + 1, grid_cols_ - 1);
    int gy0 = std::max(0, std::min(static_cast<int>(fy), grid_rows_ - 1));
    int gy1 = std::min(gy0 + 1, grid_rows_ - 1);

    float u = fx - gx0;
    float v = fy - gy0;

    const auto& G = gains_[ch];
    float g00 = G[gy0 * grid_cols_ + gx0];
    float g10 = G[gy0 * grid_cols_ + gx1];
    float g01 = G[gy1 * grid_cols_ + gx0];
    float g11 = G[gy1 * grid_cols_ + gx1];

    return (g00 * (1 - u) + g10 * u) * (1 - v) +
        (g01 * (1 - u) + g11 * u) * v;
}

int LSCGridCorrection::writeRawFile(const std::string& filename, const std::vector<uint16_t>& data) {
    std::ofstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        std::cout<<"Cannot open file for writing: " + filename;
        return -1;
    }
    file.write(reinterpret_cast<const char*>(data.data()), data.size() * sizeof(uint16_t));
    if (!file) {
        std::cout << "Failed to write file: " + filename;
        return -1;
    }
}

std::vector<uint16_t> LSCGridCorrection::readRawFile(const std::string& filename, int width, int height) {
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open file: " + filename);
    }

    const std::size_t expectedBytes = static_cast<std::size_t>(width) * height * sizeof(uint16_t);
    file.seekg(0, std::ios::end);
    const std::size_t fileSize = static_cast<std::size_t>(file.tellg());
    file.seekg(0, std::ios::beg);

    if (fileSize != expectedBytes) {
        throw std::runtime_error("File size mismatch: expected " + std::to_string(expectedBytes) +
            " bytes, got " + std::to_string(fileSize) + " bytes.");
    }

    std::vector<uint16_t> data(width * height);
    file.read(reinterpret_cast<char*>(data.data()), expectedBytes);
    if (!file) {
        throw std::runtime_error("Failed to read file: " + filename);
    }
    return data;
}

/**
 * @brief 从均匀标定 RAW 图生成四个通道的增益表
 * @param raw   输入的标定图像（RGGB 排列）
 * @param w     图像宽度
 * @param h     图像高度
 * @param gc    网格列数
 * @param gr    网格行数
 * @param lsc   需要填充增益表的校正对象
 */
void LSCGridCorrection::generateGainTables(const std::vector<uint16_t>& raw, int w, int h,
    int gc, int gr, LSCGridCorrection& lsc) {

    gain_ch = GenerateGainTables(raw);
    //// ---- 1. 计算中心区域（10% 窗口）各通道参考值 ----
    //int cx0 = w / 2 - w / 20, cx1 = w / 2 + w / 20;
    //int cy0 = h / 2 - h / 20, cy1 = h / 2 + h / 20;
    //double sum[4] = { 0.0 };
    //int cnt[4] = { 0 };
    //for (int y = cy0; y < cy1; ++y) {
    //    for (int x = cx0; x < cx1; ++x) {
    //        int ch = (y & 1) ? ((x & 1) ? 3 : 2) : ((x & 1) ? 1 : 0);
    //        sum[ch] += raw[y * w + x];
    //        cnt[ch]++;
    //    }
    //}
    //double ref[4];
    //for (int ch = 0; ch < 4; ++ch)
    //    ref[ch] = (cnt[ch] > 0) ? (sum[ch] / cnt[ch]) : 1.0;

    //// ---- 2. 遍历网格节点，计算每个节点四个通道的增益 ----
    //std::vector<float> gains[4];
    //for (int ch = 0; ch < 4; ++ch)
    //    gains[ch].resize(gc * gr);

    //float step_x = (w - 1) / static_cast<float>(gc - 1);
    //float step_y = (h - 1) / static_cast<float>(gr - 1);
    //const int RADIUS = 2;  // 采样窗口半径 2（即 5x5 窗口）

    //for (int gy = 0; gy < gr; ++gy) {
    //    for (int gx = 0; gx < gc; ++gx) {
    //        int nx = static_cast<int>(std::round(gx * step_x));
    //        int ny = static_cast<int>(std::round(gy * step_y));

    //        double node_sum[4] = { 0.0 };
    //        int node_cnt[4] = { 0 };

    //        for (int dy = -RADIUS; dy <= RADIUS; ++dy) {
    //            for (int dx = -RADIUS; dx <= RADIUS; ++dx) {
    //                int px = std::clamp(nx + dx, 0, w - 1);
    //                int py = std::clamp(ny + dy, 0, h - 1);
    //                int ch = (py & 1) ? ((px & 1) ? 3 : 2) : ((px & 1) ? 1 : 0);
    //                node_sum[ch] += raw[py * w + px];
    //                node_cnt[ch]++;
    //            }
    //        }

    //        for (int ch = 0; ch < 4; ++ch) {
    //            float mean = (node_cnt[ch] > 0) ? (node_sum[ch] / node_cnt[ch]) : 1.0f;
    //            float gain = (mean > 0.1f && ref[ch] > 0.1f) ? (ref[ch] / mean) : 1.0f;
    //            //gains[ch][gy * gc + gx] = std::clamp(gain, 1.0f, 4.0f);
    //            gains[ch][gy * gc + gx] = gain;

    //        }
    //    }
    //}
    gain_ch = GenerateGainTables(raw);
    for (int ch = 0; ch < 4; ++ch)
    {
        for (int i = 0; i < TOTAL_NODES; i++)
        {

            lsc.gains_[ch][i] = gain_ch[ch][i];
        }
    }
    // ---- 3. 将生成的增益表设置到校正对象中 ----
    /*for (int ch = 0; ch < 4; ++ch)
        lsc.setGainTable(ch, gains_[ch]);*/
}

/**
 * @brief 将增益图保存为 PGM 格式（灰度图，亮度代表增益大小）
 * @param map     增益矩阵（按行优先存储）
 * @param w       图像宽度
 * @param h       图像高度
 * @param fname   输出文件名
 * @param min_g   显示的最小增益（钳位）
 * @param max_g   显示的最大增益（钳位）
 */
void LSCGridCorrection::saveGainMap(const std::vector<float>& map, int w, int h,
    const std::string& fname,
    float min_g = 1.0f, float max_g = 2.5f) {
    std::vector<unsigned char> img(w * h);
    for (int i = 0; i < w * h; ++i) {
        float g = std::clamp(map[i], min_g, max_g);
        img[i] = static_cast<unsigned char>((g - min_g) / (max_g - min_g) * 255.0f);
    }
    std::ofstream fout(fname, std::ios::binary);
    fout << "P5\n" << w << " " << h << "\n255\n";
    fout.write(reinterpret_cast<const char*>(img.data()), img.size());
}

std::array<std::array<double, TOTAL_NODES>, 4> GenerateGainTables(const std::vector<uint16_t>& raw)
{
    // 2. 分 17*13 块，计算各 RGGB 通道平均值
    double sum[4][TOTAL_NODES] = {};
    int cnt[4][TOTAL_NODES] = {};

    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            int kx = static_cast<int>(x / BlockWidth);
            int ky = static_cast<int>(y / BlockHeight);
            // 边界保护
            if (kx >= GRID_COLS) kx = GRID_COLS - 1;
            if (ky >= GRID_ROWS) ky = GRID_ROWS - 1;

            int ch = (y & 1) ? ((x & 1) ? 3 : 2) : ((x & 1) ? 1 : 0);
            int idx = ky * GRID_COLS + kx;
            sum[ch][idx] += raw[y * WIDTH + x];
            cnt[ch][idx]++;
        }
    }

    // 3. 计算每个块各通道的平均值
    double aver[4][TOTAL_NODES] = {};
    double ch_max[4] = {};

    for (int ch = 0; ch < 4; ++ch) {
        for (int i = 0; i < TOTAL_NODES; ++i) {
            aver[ch][i] = (cnt[ch][i] > 0) ? (sum[ch][i] / cnt[ch][i]) : 1.0;
            if (aver[ch][i] > ch_max[ch]) {
                ch_max[ch] = aver[ch][i];
            }
        }
    }
    const char* channelNames[] = { "R", "Gr", "Gb", "B" };
    // 4. 计算增益表
    std::array<std::array<double, TOTAL_NODES>, 4> ch_gain = {};
    for (int ch = 0; ch < 4; ++ch) {
        double minAver = 65535.0, maxAver = 0.0;
        std::cout << "\n**Channel " << channelNames[ch] << " Average: ";
        for (int i = 0; i < TOTAL_NODES; ++i) {
            //ch_gain[ch][i] = (ch_max[ch] > 0.0) ? (aver[ch][i] / ch_max[ch]) : 1.0;
            ch_gain[ch][i] = (ch_max[ch] > 0.0) ? (ch_max[ch] / aver[ch][i]) : 1.0;
            minAver = std::min(minAver, aver[ch][i]);
            maxAver = std::max(maxAver, aver[ch][i]);
            if (i % GRID_COLS == 0) std::cout << "\n";
            std::cout << std::left << std::setw(8) << std::setprecision(6) << aver[ch][i];
        }
        std::cout << "\n **Channel " << channelNames[ch]
            << ": Average range [" << minAver << ", " << maxAver << "]\n";
    }
    return ch_gain;
}