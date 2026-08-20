#include "LSCGain.h"

int main() {
    try {
        // 1.创建 LSC 校正器,生成时间与设置输入、输出文件名
        LSCGridCorrection lsc(WIDTH, HEIGHT, GRID_COLS, GRID_ROWS);
        std::string timeStamp = lsc.getCurrentTimeString();
        const std::string inputRawFile = "Leo_FBColor_Calibration.4032X3024.unpack10_rggb.raw";
        const std::string outputRawFile = "corrected_" + timeStamp + ".raw";
        const std::string heatmapFile = "gain_heatmap_" + timeStamp + ".pgm";
        // 2. 读取标定 RAW 图像
        std::cout << "Reading raw file...\n";
        std::vector<uint16_t> raw = lsc.readRawFile(inputRawFile);

        // 3. 并生成增益表
        std::cout << "Generating gain tables...\n";
        lsc.generateGainTables(raw);

        // 4. 执行校正
        std::cout << "Applying LSC correction...\n";
        std::vector<uint16_t> corrected(WIDTH * HEIGHT);
        lsc.correctImage(raw, corrected);

        // 5. 保存校正后的 RAW 图像
        std::cout << "Saving corrected image...\n";
        lsc.writeRawFile(outputRawFile, corrected);
        std::cout << "Saved " << outputRawFile << " (size: " << corrected.size() << " pixels)\n";

        // 6. 生成并保存 R 通道的增益热图（用于可视化）
        std::cout << "Generating gain heatmap...\n";
        std::vector<float> gainMap(WIDTH * HEIGHT);
        lsc.saveGainMap(gainMap, 0, heatmapFile, 1.0f);//channel{0:R、1:Gr、2:Gb、3:B}、gain_weight:增强增益权重
        std::cout << "Saved " << heatmapFile << "\n";

        std::cout << "All tasks completed successfully!\n";
        return 0;

    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return -1;
    }
}