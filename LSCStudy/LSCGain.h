#pragma once
#include <cmath>
// <cstdint>  提供精确宽度的整数类型,td::vector<uint16_t> raw(...);  uint16_t = 无符号16位整数
// uint16_t 保证是 2 字节（0~65535），适合存储 RAW 像素值;其他类型如 uint8_t、int32_t 也可用
#include <cstdint>  
#include <array>

#include <vector>
#include <string>
#include <iostream>
#include <fstream>
#include <algorithm>
#include <iomanip>
#include <chrono>

constexpr int WIDTH = 4032;
constexpr int HEIGHT = 3024;
constexpr int GRID_COLS = 17;
constexpr int GRID_ROWS = 13;

constexpr int TOTAL_NODES = GRID_COLS * GRID_ROWS;
constexpr double BlockWidth = static_cast<double>(WIDTH) / static_cast<double>(GRID_COLS);
constexpr double BlockHeight = static_cast<double>(HEIGHT) / static_cast<double>(GRID_ROWS);

extern std::array<std::array<double, TOTAL_NODES>, 4> gain_ch;
// =============================================================================
//                              LSC 校正核心类
// =============================================================================
/**@ brief 基于网格的镜头阴影校正（LSC）类
 *   使用 17x13 增益网格，支持 RGGB 拜耳阵列四个通道独立校正
 */
class LSCGridCorrection {
public:
    // @param 图像宽度、图像高度、网格列数、网格行数
    LSCGridCorrection(int weiht, int height, int grid_cols, int grid_rows);

    // 设置指定通道的增益表（必须与网格尺寸匹配）
    void setGainTable(int channel, const std::vector<float>& gain_table);

    /**
     * @brief 对输入 RAW 图像进行 LSC 校正
     * @param in  输入图像（原始数据）
     * @param out 输出图像（校正后），需预先分配内存
     */
    void correctImage(const std::vector<uint16_t>& raw_input, std::vector<uint16_t>& raw_output);

    /// 获取特定像素的增益值（用于调试或热图生成）
    float getGainAtPixel(int x, int y, int channel) const;
    std::vector<uint16_t> readRawFile(const std::string& filename);
    int writeRawFile(const std::string& filename, const std::vector<uint16_t>& data);
    void generateGainTables(const std::vector<uint16_t>& raw);
    void saveGainMap(std::vector<float>& gain_map,const int channel,
        const std::string& fname,
        float gain_weigth);
    std::array<std::array<double, TOTAL_NODES>, 4> GenerateGainTables(const std::vector<uint16_t>& raw);
    std::string getCurrentTimeString();
public:
    static const std::array < const char*, 4 > channelNames;
private:
    // @brief 对指定通道的像素进行双线性插值，计算精确增益
    float interpolateGain(int x, int y, int channel) const;

    const int width_, height_;
    const int grid_cols_, grid_rows_;
    float step_x_, step_y_;
    std::vector<float> gains_[4];  // 0:R, 1:Gr, 2:Gb, 3:B
    
};
