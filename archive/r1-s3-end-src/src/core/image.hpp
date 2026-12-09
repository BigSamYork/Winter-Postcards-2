#pragma once
#include <string>
#include <vector>
#include <cstdint>

namespace wp {
// Writes RGBA8 pixels as PNG (or JPEG if the name ends with .jpg) using WIC.
void writeImage(const std::wstring& path, int w, int h, const std::vector<uint8_t>& rgba, float jpegQuality = 0.92f);
// Reads any WIC-supported image as RGBA8. Returns false if it cannot be decoded.
bool readImage(const std::wstring& path, int& w, int& h, std::vector<uint8_t>& rgba);
}
