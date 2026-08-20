#include "LSCGain.h"

const std::array < const char*, 4 > LSCGridCorrection::channelNames = { "R", "Gr", "Gb", "B" };

/**
 * @brief 基于网格的镜头阴影校正（LSC）类
 *        使用 17x13 增益网格，支持 RGGB 拜耳阵列四个通道独立校正
 */
LSCGridCorrection::LSCGridCorrection(int w, int h, int gc, int gr)
    : width_(w), height_(h), grid_cols_(gc), grid_rows_(gr) {
    step_x_ = static_cast<float>(width_ - 1) / (grid_cols_ - 1);
    step_y_ = static_cast<float>(height_ - 1) / (grid_rows_ - 1);
    for (int i = 0; i < 4; ++i)
    {
        gains_[i].assign(grid_rows_ * grid_cols_, 1.0f);
    }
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

std::vector<uint16_t> LSCGridCorrection::readRawFile(const std::string& filename) {
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open file: " + filename);
    }

    const std::size_t expectedBytes = static_cast<std::size_t>(width_) * height_ * sizeof(uint16_t);
    file.seekg(0, std::ios::end);
    const std::size_t fileSize = static_cast<std::size_t>(file.tellg());
    file.seekg(0, std::ios::beg);

    if (fileSize != expectedBytes) {
        throw std::runtime_error("File size mismatch: expected " + std::to_string(expectedBytes) +
            " bytes, got " + std::to_string(fileSize) + " bytes.");
    }

    std::vector<uint16_t> data(width_ * height_);
    file.read(reinterpret_cast<char*>(data.data()), expectedBytes);
    if (!file) {
        throw std::runtime_error("Failed to read file: " + filename);
    }
    return data;
}

/**
 * @brief 从均匀标定 RAW 图生成四个通道的增益表
 * @param raw   输入的标定图像（RGGB 排列）
 */
void LSCGridCorrection::generateGainTables(const std::vector<uint16_t>& raw) {
    std::array<std::array<double, TOTAL_NODES>, 4> gain_ch;
    gain_ch = GenerateGainTables(raw);
    for (int ch = 0; ch < 4; ++ch)
    {
        double minGain = 65535.0, maxGain = 0.0;
        std::cout << "\n**Channel " << channelNames[ch] << " Gain: ";
        for (int i = 0; i < TOTAL_NODES; i++)
        {
            gains_[ch][i] = gain_ch[ch][i];
            minGain = std::min(minGain, gain_ch[ch][i]);
            maxGain = std::max(maxGain, gain_ch[ch][i]);
            if (i % grid_cols_ == 0) std::cout << "\n";
            std::cout << std::left << std::setw(8) << std::setprecision(6) << gains_[ch][i];
        }
        std::cout << "\n **Channel " << channelNames[ch]
            << ": Gain range [" << minGain << ", " << maxGain << "]\n";
    }
}

/**
 * @brief 将增益图保存为 PGM 格式（灰度图，亮度代表增益大小）
 * @param map     增益矩阵（按行优先存储）
 * @param ch       颜色通道0:R、1:Gr、2:Gb、3:B
 * @param fname   输出文件名
 * @param gain_w   额外增益权重
 */
void LSCGridCorrection::saveGainMap(std::vector<float>& map,const int ch,
    const std::string& fname,
    float gain_w = 1.0f) {
    for (int y = 0; y < height_; ++y) {
        for (int x = 0; x < width_; ++x) {
            //int ch = (y & 1) ? ((x & 1) ? 3 : 2) : ((x & 1) ? 1 : 0);
            map[y * width_ + x] = getGainAtPixel(x, y, ch);  // 0:R 通道
        }
    }
    std::vector<unsigned char> img(width_ * height_);
    float min_g = map[0], max_g = map[0];
    for (int i = 0; i < width_ * height_; ++i) {
        min_g = std::min(min_g, map[i]);
        max_g = std::max(max_g, map[i]);
        img[i] = static_cast<unsigned char>((img[i] - min_g) / (max_g - min_g) * 255.0f * gain_w);
    }
    std::ofstream fout(fname, std::ios::binary);
    fout << "P5\n" << width_ << " " << height_ << "\n255\n";
    fout.write(reinterpret_cast<const char*>(img.data()), img.size());
}

std::array<std::array<double, TOTAL_NODES>, 4> LSCGridCorrection::GenerateGainTables(const std::vector<uint16_t>& raw)
{
    // 2. 分 17*13 块，计算各 RGGB 通道平均值
    double sum[4][TOTAL_NODES] = {};
    int cnt[4][TOTAL_NODES] = {};

    for (int y = 0; y < height_; ++y) {
        for (int x = 0; x < width_; ++x) {
            int kx = static_cast<int>(x / BlockWidth);
            int ky = static_cast<int>(y / BlockHeight);
            // 边界保护
            if (kx >= grid_cols_) kx = grid_cols_ - 1;
            if (ky >= grid_rows_) ky = grid_rows_ - 1;

            int ch = (y & 1) ? ((x & 1) ? 3 : 2) : ((x & 1) ? 1 : 0);
            int idx = ky * grid_cols_ + kx;
            sum[ch][idx] += raw[y * width_ + x];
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
            if (i % grid_cols_ == 0) std::cout << "\n";
            std::cout << std::left << std::setw(8) << std::setprecision(6) << aver[ch][i];
        }
        std::cout << "\n **Channel " << channelNames[ch]
            << ": Average range [" << minAver << ", " << maxAver << "]\n";
    }
    return ch_gain;
}

/**
 * @brief 获取当前时间的字符串表示
 * @param format 时间格式，默认 "YYYYMMDD_HHMMSS"
 * @return 时间戳字符串
 */
std::string LSCGridCorrection::getCurrentTimeString() {
    auto now = std::chrono::system_clock::now();
    auto now_time_t = std::chrono::system_clock::to_time_t(now);

    std::tm local_tm = {};  // 初始化为零
    // localtime_s 的签名：errno_t localtime_s(tm* tm, const time_t* time)
    if (localtime_s(&local_tm, &now_time_t) != 0) {
        throw std::runtime_error("Failed to get local time");
    }

    std::ostringstream oss;
    oss << std::put_time(&local_tm, "%Y%m%d_%H%M%S");
    return oss.str();
}