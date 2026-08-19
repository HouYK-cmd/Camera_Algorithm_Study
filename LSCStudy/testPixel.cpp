#include <vector>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string>
#include <stdexcept>  // 用于异常处理
std::vector<uint16_t> readRawFile(const std::string& filename, int width, int height);
int main() {
    // 图像尺寸常量（使用 constexpr 编译期确定）
    constexpr int WIDTH = 4032;     constexpr int HEIGHT = 3024;
    // 要查询的像素坐标（左上角为 (0,0)）
    constexpr int TARGET_X = 3938;  constexpr int TARGET_Y = 2915;
    // 输入文件名（由之前的 LSC 校正程序生成）
    const std::string filename = "corrected5.raw";

    try {
        // 读取校正后的 RAW 数据
        std::vector<uint16_t> raw = readRawFile(filename, WIDTH, HEIGHT);

        // 计算目标像素的一维索引（行优先存储）
        std::size_t index = static_cast<std::size_t>(TARGET_Y) * WIDTH + TARGET_X;
        uint16_t pixel_value = raw[index];

        // 打印结果（注：这是校正后的值，因为输入文件是 corrected5.raw）
        std::cout << "Pixel (" << TARGET_X << ", " << TARGET_Y
            << ") value in corrected file: " << pixel_value << std::endl;

        // 可选：打印该值的十六进制表示（便于观察高低字节）
        std::cout << "Hex: 0x" << std::hex << pixel_value << std::dec << std::endl;
        std::cout << "Oct: 0" << std::oct << pixel_value << std::dec << std::endl;

        return 0;
    }
    catch (const std::exception& e) {
        // 捕获并显示所有异常
        std::cerr << "Error: " << e.what() << std::endl;
        return -1;
    }
}

/**
 * @brief 从二进制文件中读取 uint16_t 类型的 RAW 图像数据
 * @param filename 输入文件名
 * @param width  图像宽度（像素）
 * @param height 图像高度（像素）
 * @return 包含图像数据的 std::vector<uint16_t>
 * @throws std::runtime_error 如果文件无法打开、大小不匹配或读取失败
 */
std::vector<uint16_t> readRawFile(const std::string& filename, int width, int height) {
    // 打开文件（二进制模式）
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open file: " + filename);
    }

    // 预期数据总字节数（每个像素占2字节）
    const std::size_t expectedBytes = static_cast<std::size_t>(width) * height * sizeof(uint16_t);

    // 获取文件实际大小（用于校验）
    file.seekg(0, std::ios::end);
    const std::size_t fileSize = static_cast<std::size_t>(file.tellg());
    file.seekg(0, std::ios::beg);

    if (fileSize != expectedBytes) {
        throw std::runtime_error("File size mismatch: expected " + std::to_string(expectedBytes) +
            " bytes, got " + std::to_string(fileSize) + " bytes.");
    }

    // 分配内存
    std::vector<uint16_t> data(width * height);

    // 读取全部数据
    file.read(reinterpret_cast<char*>(data.data()), expectedBytes);
    if (!file) {
        throw std::runtime_error("Failed to read file: " + filename);
    }

    file.close();
    return data;
}

