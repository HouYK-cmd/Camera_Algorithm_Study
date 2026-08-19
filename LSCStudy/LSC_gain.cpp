#include <vector>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string>
#include <array>
#include <stdexcept>
#include <iomanip>

constexpr int WIDTH = 4032;
constexpr int HEIGHT = 3024;
constexpr int GRID_COLS = 17;
constexpr int GRID_ROWS = 13;
constexpr int TOTAL_NODES = GRID_COLS * GRID_ROWS;
const std::string inputRawFile = "Leo_FBColor_Calibration.4032X3024.unpack10_rggb.raw";
constexpr double BlockWidth = static_cast<double>(WIDTH) / static_cast<double>(GRID_COLS);
constexpr double BlockHeight = static_cast<double>(HEIGHT) / static_cast<double>(GRID_ROWS);

int main() {
    // 1. 读取标定 RAW 图像
    std::cout << "Reading raw file...\n";
    std::ifstream file(inputRawFile, std::ios::binary);
    if (!file.is_open()) {
		std::cout << "Cannot open file: " + inputRawFile << std::endl; return -1;
    }
    std::vector<uint16_t> raw(WIDTH * HEIGHT);
    const std::size_t expectedBytes = static_cast<std::size_t>(WIDTH) * HEIGHT * sizeof(uint16_t);
    file.read(reinterpret_cast<char*>(raw.data()), expectedBytes);
    if (!file) {
        std::cout << "Failed to read file: " + inputRawFile << std::endl; return -1;
    }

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
            ch_gain[ch][i] = (ch_max[ch] > 0.0) ? (aver[ch][i] / ch_max[ch]) : 1.0;
            minAver = std::min(minAver, aver[ch][i]);
            maxAver = std::max(maxAver, aver[ch][i]);
            if (i % GRID_COLS == 0) std::cout << "\n";
            std::cout << std::left << std::setw(8) << std::setprecision(6) << aver[ch][i];
        }
        std::cout << "\n **Channel " << channelNames[ch]
            << ": Average range [" << minAver << ", " << maxAver << "]\n";
    }

    // 5. 输出统计信息
    for (int ch = 0; ch < 4; ++ch) {
        double minGain = 1.0, maxGain = 0.0;
        std::cout << "\n**Channel " << channelNames[ch] << " gain: \n";
        for (int i = 0; i < TOTAL_NODES; ++i) {
            minGain = std::min(minGain, ch_gain[ch][i]);
            maxGain = std::max(maxGain, ch_gain[ch][i]);
			if (i % GRID_COLS == 0) std::cout << "\n";
            std::cout << std::left << std::setw(9) << std::setprecision(5) << ch_gain[ch][i];
        }
        std::cout << "\n **Channel " << channelNames[ch]
            << ": gain range [" << minGain << ", " << maxGain << "]\n";
    }

    std::cout << "\n*** All tasks completed successfully! ***\n";
	system("pause");
    return 0;
}