#pragma once
#include <vector>
#include <string>

constexpr int WIDTH = 4032;
constexpr int HEIGHT = 3024;
constexpr int GRID_COLS = 17;
constexpr int GRID_ROWS = 13;
constexpr int TOTAL_NODES = GRID_COLS * GRID_ROWS;
constexpr double BlockWidth = static_cast<double>(WIDTH) / static_cast<double>(GRID_COLS);
constexpr double BlockHeight = static_cast<double>(HEIGHT) / static_cast<double>(GRID_ROWS);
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
    LSCGridCorrection(int w, int h, int gc, int gr);

    /// 设置指定通道的增益表（必须与网格尺寸匹配）
    void setGainTable(int ch, const std::vector<float>& g);

    /**
     * @brief 对输入 RAW 图像进行 LSC 校正
     * @param in  输入图像（原始数据）
     * @param out 输出图像（校正后），需预先分配内存
     */
    void correctImage(const std::vector<uint16_t>& in, std::vector<uint16_t>& out);

    /// 获取特定像素的增益值（用于调试或热图生成）
    float getGainAtPixel(int x, int y, int ch) const;
    std::vector<uint16_t> readRawFile(const std::string& filename, int width, int height);
    int writeRawFile(const std::string& filename, const std::vector<uint16_t>& data);
    void generateGainTables(const std::vector<uint16_t>& raw, int w, int h, 
        int gc, int gr, LSCGridCorrection& lsc);
    void saveGainMap(const std::vector<float>& map, int w, int h,
        const std::string& fname,
        float min_g = 1.0f, float max_g = 2.5f);
    std::array<std::array<double, TOTAL_NODES>, 4> GenerateGainTables(const std::vector<uint16_t>& raw);
public:
    int width_, height_;
private:
    /**
     * @brief 对指定通道的像素进行双线性插值，计算精确增益
     */
    float interpolateGain(int x, int y, int ch) const;


    int grid_cols_, grid_rows_;
    float step_x_, step_y_;
//public:
    std::vector<float> gains_[4];  // 0:R, 1:Gr, 2:Gb, 3:B
};