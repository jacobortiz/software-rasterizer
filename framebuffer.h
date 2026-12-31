#pragma once

#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

struct Color {
    std::uint8_t r = 0, g = 0, b = 0;
};

// A grid of pixels in memory. (0, 0) is the bottom-left corner, x grows to
// the right and y grows upward, which matches the usual maths convention.
class Framebuffer {
public:
    Framebuffer(int width, int height)
        : width_(width), height_(height), pixels_(static_cast<std::size_t>(width) * height) {}

    int width() const { return width_; }
    int height() const { return height_; }

    void clear(Color c) { pixels_.assign(pixels_.size(), c); }

    // Out-of-range writes are ignored, so drawing code may run off the edge.
    void set_pixel(int x, int y, Color c) {
        if (x < 0 || y < 0 || x >= width_ || y >= height_) return;
        pixels_[static_cast<std::size_t>(y) * width_ + x] = c;
    }

    Color get_pixel(int x, int y) const {
        if (x < 0 || y < 0 || x >= width_ || y >= height_) return {};
        return pixels_[static_cast<std::size_t>(y) * width_ + x];
    }

    // Writes an uncompressed 24-bit BMP, which every OS image viewer opens.
    bool write_bmp(const std::string& path) const {
        const std::uint32_t row_size = (static_cast<std::uint32_t>(width_) * 3 + 3) & ~3u; // rows pad to 4 bytes
        const std::uint32_t data_size = row_size * static_cast<std::uint32_t>(height_);
        const std::uint32_t header_size = 14 + 40;

        std::ofstream out(path, std::ios::binary);
        if (!out) return false;

        auto u16 = [&](std::uint16_t v) { out.put(char(v & 0xFF)).put(char(v >> 8)); };
        auto u32 = [&](std::uint32_t v) { u16(v & 0xFFFF); u16(v >> 16); };

        // File header (14 bytes)
        out.put('B').put('M');
        u32(header_size + data_size); // file size
        u32(0);                       // reserved
        u32(header_size);             // offset to pixel data

        // Info header (40 bytes)
        u32(40);
        u32(static_cast<std::uint32_t>(width_));
        u32(static_cast<std::uint32_t>(height_)); // positive height = rows stored bottom-up
        u16(1);                                   // colour planes
        u16(24);                                  // bits per pixel
        u32(0);                                   // no compression
        u32(data_size);
        u32(2835); u32(2835);                     // 72 DPI
        u32(0); u32(0);                           // no palette

        std::vector<char> row(row_size, 0);
        for (int y = 0; y < height_; ++y) {
            for (int x = 0; x < width_; ++x) {
                const Color c = pixels_[static_cast<std::size_t>(y) * width_ + x];
                row[x * 3 + 0] = static_cast<char>(c.b); // BMP stores blue first
                row[x * 3 + 1] = static_cast<char>(c.g);
                row[x * 3 + 2] = static_cast<char>(c.r);
            }
            out.write(row.data(), row.size());
        }
        return static_cast<bool>(out);
    }

private:
    int width_, height_;
    std::vector<Color> pixels_;
};
