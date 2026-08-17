#include "robottrack_runtime/image_adapter.hpp"

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

namespace
{

using robottrack_runtime::ConvertImageToRgb;
using robottrack_runtime::ImageBufferView;
using robottrack_runtime::ImageConversionResult;
using robottrack_runtime::RgbFrame;

bool Expect(bool condition, const char * message)
{
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
    return false;
  }
  return true;
}

bool TestAc104RgbAndBgrConversion()
{
  std::vector<std::uint8_t> rgb(384 * 384 * 3, 0U);
  rgb[0] = 1;
  rgb[1] = 2;
  rgb[2] = 3;
  RgbFrame output;
  bool ok = true;
  ok &= Expect(
    ConvertImageToRgb(ImageBufferView{384, 384, 1152, "rgb8", rgb.data(), rgb.size(), 5.0},
      &output) == ImageConversionResult::kSuccess,
    "AC-104 rgb8 must convert");
  ok &= Expect(output.rgb[0] == 1 && output.rgb[1] == 2 && output.rgb[2] == 3,
    "AC-104 rgb8 order must be retained");

  std::vector<std::uint8_t> bgr(384 * 1156, 0U);
  bgr[0] = 9;
  bgr[1] = 8;
  bgr[2] = 7;
  ok &= Expect(
    ConvertImageToRgb(ImageBufferView{384, 384, 1156, "bgr8", bgr.data(), bgr.size(), 6.0},
      &output) == ImageConversionResult::kSuccess,
    "AC-104 padded bgr8 must convert row by row");
  ok &= Expect(output.stride == 1152 && output.rgb.size() == 384 * 384 * 3,
    "AC-104 output must be contiguous");
  ok &= Expect(output.rgb[0] == 7 && output.rgb[1] == 8 && output.rgb[2] == 9,
    "AC-104 bgr8 channels must swap");
  return ok;
}

bool TestAc104RejectsAmbiguousInput()
{
  std::vector<std::uint8_t> bytes(384 * 384 * 3, 0U);
  RgbFrame output;
  bool ok = true;
  ok &= Expect(
    ConvertImageToRgb(ImageBufferView{0, 384, 0, "rgb8", bytes.data(), bytes.size(), 1.0},
      &output) == ImageConversionResult::kInvalidDimensions,
    "AC-104 zero dimensions must fail");
  ok &= Expect(
    ConvertImageToRgb(ImageBufferView{384, 384, 1152, "mono8", bytes.data(), bytes.size(), 1.0},
      &output) == ImageConversionResult::kUnsupportedEncoding,
    "AC-104 unsupported encoding must fail");
  ok &= Expect(
    ConvertImageToRgb(ImageBufferView{384, 384, 1152, "rgb8", bytes.data(), 100, 1.0},
      &output) == ImageConversionResult::kShortBuffer,
    "AC-104 short buffer must fail");
  return ok;
}

bool TestAc208BicubicResizeAndChannelOrder()
{
  constexpr std::size_t kStep = 8;
  std::vector<std::uint8_t> bgr(2 * kStep, 0U);
  for (std::size_t row = 0; row < 2; ++row) {
    for (std::size_t column = 0; column < 2; ++column) {
      bgr[row * kStep + column * 3] = 30;
      bgr[row * kStep + column * 3 + 1] = 20;
      bgr[row * kStep + column * 3 + 2] = 10;
    }
  }
  RgbFrame output;
  bool ok = true;
  ok &= Expect(
    ConvertImageToRgb(ImageBufferView{2, 2, kStep, "bgr8", bgr.data(), bgr.size(), 7.0},
      &output) == ImageConversionResult::kSuccess,
    "AC-208 arbitrary positive dimensions must resize");
  ok &= Expect(
    output.width == 384 && output.height == 384 && output.stride == 1152 &&
    output.rgb.size() == 384 * 384 * 3 && output.stamp_sec == 7.0,
    "AC-208 resized output must satisfy the exact engine contract");
  for (std::size_t pixel = 0; pixel < output.rgb.size() / 3; ++pixel) {
    if (output.rgb[pixel * 3] != 10 || output.rgb[pixel * 3 + 1] != 20 ||
      output.rgb[pixel * 3 + 2] != 30)
    {
      ok &= Expect(false, "AC-208 bicubic uniform image and BGR swap must be exact");
      break;
    }
  }
  return ok;
}

}  // namespace

int main()
{
  const bool ok = TestAc104RgbAndBgrConversion() && TestAc104RejectsAmbiguousInput() &&
    TestAc208BicubicResizeAndChannelOrder();
  if (ok) {
    std::cout << "3 image adapter tests passed\n";
  }
  return ok ? 0 : 1;
}
