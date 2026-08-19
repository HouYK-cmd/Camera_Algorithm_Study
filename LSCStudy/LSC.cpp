#include <vector>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <string>
#include <stdexcept>
// ---- 常量定义 ----
constexpr int WIDTH = 4032;
constexpr int HEIGHT = 3024;
constexpr int GRID_COLS = 17;
constexpr int GRID_ROWS = 13;
const std::string inputRawFile = "Leo_FBColor_Calibration.4032X3024.unpack10_rggb.raw";

const int RADIUS = 16;
const float GAIN_MAX = 5.0f;
const std::string outputRawFile = std::to_string(RADIUS) + "_corrected_" + std::to_string(GAIN_MAX) + ".raw";
const std::string heatmapFile = std::to_string(RADIUS) + "_gain_heatmap_" + std::to_string(GAIN_MAX) + ".pgm";

// =============================================================================
// 1. 文件 I/O 工具函数
// =============================================================================

/**
 * @brief 从二进制文件中读取 uint16_t 类型的 RAW 图像数据
 * @param filename 输入文件名
 * @param width   图像宽度（像素）
 * @param height  图像高度（像素）
 * @return 包含图像数据的 std::vector<uint16_t>
 * @throws std::runtime_error 如果文件无法打开、大小不匹配或读取失败
 */
std::vector<uint16_t> readRawFile(const std::string& filename, int width, int height) {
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
 * @brief 将 uint16_t 类型的 RAW 图像数据写入二进制文件
 * @param filename 输出文件名
 * @param data    图像数据
 * @throws std::runtime_error 如果文件无法打开或写入失败
 */
void writeRawFile(const std::string& filename, const std::vector<uint16_t>& data) {
    std::ofstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open file for writing: " + filename);
    }
    file.write(reinterpret_cast<const char*>(data.data()), data.size() * sizeof(uint16_t));
    if (!file) {
        throw std::runtime_error("Failed to write file: " + filename);
    }
}

// =============================================================================
// 2. LSC 校正核心类（保持不变，仅优化注释）
// =============================================================================

/**
 * @brief 基于网格的镜头阴影校正（LSC）类
 *        使用 17x13 增益网格，支持 RGGB 拜耳阵列四个通道独立校正
 */
class LSCGridCorrection {
public:
    /**
     * @param w  图像宽度
     * @param h  图像高度
     * @param gc 网格列数
     * @param gr 网格行数
     */
    LSCGridCorrection(int w, int h, int gc, int gr)
        : width_(w), height_(h), grid_cols_(gc), grid_rows_(gr) {
        step_x_ = static_cast<float>(width_ - 1) / (grid_cols_ - 1);
        step_y_ = static_cast<float>(height_ - 1) / (grid_rows_ - 1);
        for (int i = 0; i < 4; ++i)
            gains_[i].assign(grid_rows_ * grid_cols_, 1.0f);
    }

    /// 设置指定通道的增益表（必须与网格尺寸匹配）
    void setGainTable(int ch, const std::vector<float>& g) {
        if (g.size() == gains_[ch].size())
            gains_[ch] = g;
    }

    /**
     * @brief 对输入 RAW 图像进行 LSC 校正
     * @param in  输入图像（原始数据）
     * @param out 输出图像（校正后），需预先分配内存
     */
    void correctImage(const std::vector<uint16_t>& in, std::vector<uint16_t>& out) {
        for (int y = 0; y < height_; ++y) {
            for (int x = 0; x < width_; ++x) {
                int ch = (y & 1) ? ((x & 1) ? 3 : 2) : ((x & 1) ? 1 : 0);
                float gain = interpolateGain(x, y, ch);
                out[y * width_ + x] = static_cast<uint16_t>(
                    std::min(in[y * width_ + x] * gain, 65535.0f));
            }
        }
    }

    /// 获取特定像素的增益值（用于调试或热图生成）
    float getGainAtPixel(int x, int y, int ch) const {
        return interpolateGain(x, y, ch);
    }

private:
    /**
     * @brief 对指定通道的像素进行双线性插值，计算精确增益
     */
    float interpolateGain(int x, int y, int ch) const {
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

    int width_, height_;
    int grid_cols_, grid_rows_;
    float step_x_, step_y_;
    std::vector<float> gains_[4];  // 0:R, 1:Gr, 2:Gb, 3:B
};

// =============================================================================
// 3. 辅助功能：生成增益表 & 保存增益热图
// =============================================================================

/**
 * @brief 从均匀标定 RAW 图生成四个通道的增益表
 * @param raw   输入的标定图像（RGGB 排列）
 * @param w     图像宽度
 * @param h     图像高度
 * @param gc    网格列数
 * @param gr    网格行数
 * @param lsc   需要填充增益表的校正对象
 */
void generateGainTables(const std::vector<uint16_t>& raw, int w, int h,
    int gc, int gr, LSCGridCorrection& lsc) {
    // ---- 1. 计算中心区域（10% 窗口）各通道参考值 ----
    int cx0 = w / 2 - w / 20, cx1 = w / 2 + w / 20;
    int cy0 = h / 2 - h / 20, cy1 = h / 2 + h / 20;
    double sum[4] = { 0.0 };
    int cnt[4] = { 0 };
    for (int y = cy0; y < cy1; ++y) {
        for (int x = cx0; x < cx1; ++x) {
            int ch = (y & 1) ? ((x & 1) ? 3 : 2) : ((x & 1) ? 1 : 0);
            sum[ch] += raw[y * w + x];
            cnt[ch]++;
        }
    }
    double ref[4];
    for (int ch = 0; ch < 4; ++ch)
        ref[ch] = (cnt[ch] > 0) ? (sum[ch] / cnt[ch]) : 1.0;

    // ---- 2. 遍历网格节点，计算每个节点四个通道的增益 ----
    std::vector<float> gains[4];
    for (int ch = 0; ch < 4; ++ch)
        gains[ch].resize(gc * gr);

    float step_x = (w - 1) / static_cast<float>(gc - 1);
    float step_y = (h - 1) / static_cast<float>(gr - 1);
    const int RADIUS = 2;  // 采样窗口半径 2（即 5x5 窗口）

    for (int gy = 0; gy < gr; ++gy) {
        for (int gx = 0; gx < gc; ++gx) {
            int nx = static_cast<int>(std::round(gx * step_x));
            int ny = static_cast<int>(std::round(gy * step_y));

            double node_sum[4] = { 0.0 };
            int node_cnt[4] = { 0 };

            for (int dy = -RADIUS; dy <= RADIUS; ++dy) {
                for (int dx = -RADIUS; dx <= RADIUS; ++dx) {
                    int px = std::clamp(nx + dx, 0, w - 1);
                    int py = std::clamp(ny + dy, 0, h - 1);
                    int ch = (py & 1) ? ((px & 1) ? 3 : 2) : ((px & 1) ? 1 : 0);
                    node_sum[ch] += raw[py * w + px];
                    node_cnt[ch]++;
                }
            }

            for (int ch = 0; ch < 4; ++ch) {
                float mean = (node_cnt[ch] > 0) ? (node_sum[ch] / node_cnt[ch]) : 1.0f;
                float gain = (mean > 0.1f && ref[ch] > 0.1f) ? (ref[ch] / mean) : 1.0f;
                //gains[ch][gy * gc + gx] = std::clamp(gain, 1.0f, 4.0f);
                gains[ch][gy * gc + gx] = gain;

            }
        }
    }

    // ---- 3. 将生成的增益表设置到校正对象中 ----
    for (int ch = 0; ch < 4; ++ch)
        lsc.setGainTable(ch, gains[ch]);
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
void saveGainMap(const std::vector<float>& map, int w, int h,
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

// =============================================================================
// 4. 主程序（简洁、清晰）
// =============================================================================

int main() {
    try {
        // 1. 读取标定 RAW 图像
        std::cout << "Reading raw file...\n";
        std::vector<uint16_t> raw = readRawFile(inputRawFile, WIDTH, HEIGHT);

        // 2. 创建 LSC 校正器并生成增益表
        LSCGridCorrection lsc(WIDTH, HEIGHT, GRID_COLS, GRID_ROWS);
        std::cout << "Generating gain tables...\n";
        generateGainTables(raw, WIDTH, HEIGHT, GRID_COLS, GRID_ROWS, lsc);

        // 3. 执行校正
        std::cout << "Applying LSC correction...\n";
        std::vector<uint16_t> corrected(WIDTH * HEIGHT);
        lsc.correctImage(raw, corrected);

        // 4. 保存校正后的 RAW 图像
        std::cout << "Saving corrected image...\n";
        writeRawFile(outputRawFile, corrected);
        std::cout << "Saved " << outputRawFile << " (size: " << corrected.size() << " pixels)\n";

        // 5. 生成并保存 R 通道的增益热图（用于可视化）
        std::cout << "Generating gain heatmap...\n";
        std::vector<float> gainMap(WIDTH * HEIGHT);
        for (int y = 0; y < HEIGHT; ++y) {
            for (int x = 0; x < WIDTH; ++x) {
                int ch = (y & 1) ? ((x & 1) ? 3 : 2) : ((x & 1) ? 1 : 0);
                gainMap[y * WIDTH + x] = lsc.getGainAtPixel(x, y, 0);  // R 通道
            }
        }
        saveGainMap(gainMap, WIDTH, HEIGHT, heatmapFile, 1.0f, 2.5f);
        std::cout << "Saved " << heatmapFile << "\n";

        std::cout << "All tasks completed successfully!\n";
        return 0;

    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return -1;
    }
}