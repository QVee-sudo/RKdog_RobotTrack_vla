#include "robottrack_runtime/image_adapter.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace robottrack_runtime
{
namespace
{

constexpr std::int64_t kResampleHalf = 1LL << 21;
constexpr std::int64_t kResampleScale = 1LL << 22;

double CubicFilter(double value)
{
  constexpr double kCoefficient = -0.5;
  value = std::abs(value);
  if (value < 1.0) {
    return ((kCoefficient + 2.0) * value - (kCoefficient + 3.0)) * value * value + 1.0;
  }
  if (value < 2.0) {
    return (((kCoefficient * value - 5.0 * kCoefficient) * value +
           8.0 * kCoefficient) * value - 4.0 * kCoefficient);
  }
  return 0.0;
}

struct ResampleRow
{
  std::size_t first{0};
  std::vector<std::int32_t> weights;
};

std::vector<ResampleRow> MakeResampleRows(std::size_t input_size, std::size_t output_size)
{
  const double scale = static_cast<double>(input_size) / static_cast<double>(output_size);
  const double filter_scale = std::max(scale, 1.0);
  const double support = 2.0 * filter_scale;
  std::vector<ResampleRow> rows(output_size);
  for (std::size_t output = 0; output < output_size; ++output) {
    const double center = (static_cast<double>(output) + 0.5) * scale;
    const auto first = static_cast<std::size_t>(std::max(
        0.0, std::floor(center - support + 0.5)));
    const auto last = static_cast<std::size_t>(std::min(
        static_cast<double>(input_size), std::floor(center + support + 0.5)));
    auto & row = rows[output];
    row.first = first;
    std::vector<double> normalized(last - first);
    double sum = 0.0;
    for (std::size_t input = first; input < last; ++input) {
      const double distance = (static_cast<double>(input) + 0.5 - center) / filter_scale;
      normalized[input - first] = CubicFilter(distance);
      sum += normalized[input - first];
    }
    row.weights.reserve(normalized.size());
    for (const double weight : normalized) {
      const double scaled = weight / sum * static_cast<double>(kResampleScale);
      row.weights.push_back(static_cast<std::int32_t>(
          scaled < 0.0 ? scaled - 0.5 : scaled + 0.5));
    }
  }
  return rows;
}

std::uint8_t ClipFixed(std::int64_t value)
{
  value >>= 22;
  return static_cast<std::uint8_t>(std::max<std::int64_t>(0, std::min<std::int64_t>(255, value)));
}

std::vector<std::uint8_t> ResizeBicubicRgb(
  const std::vector<std::uint8_t> & source, std::size_t source_width,
  std::size_t source_height)
{
  const auto horizontal_rows = MakeResampleRows(source_width, kFrameWidth);
  const auto vertical_rows = MakeResampleRows(source_height, kFrameHeight);
  std::vector<std::uint8_t> horizontal(source_height * kFrameStride);
  std::vector<std::uint8_t> result(kFrameBytes);
  for (std::size_t y = 0; y < source_height; ++y) {
    for (std::size_t x = 0; x < kFrameWidth; ++x) {
      const auto & row = horizontal_rows[x];
      for (std::size_t channel = 0; channel < kFrameChannels; ++channel) {
        std::int64_t value = kResampleHalf;
        for (std::size_t index = 0; index < row.weights.size(); ++index) {
          const std::size_t source_x = row.first + index;
          value += static_cast<std::int64_t>(row.weights[index]) *
            source[(y * source_width + source_x) * kFrameChannels + channel];
        }
        horizontal[(y * kFrameWidth + x) * kFrameChannels + channel] = ClipFixed(value);
      }
    }
  }
  for (std::size_t y = 0; y < kFrameHeight; ++y) {
    const auto & row = vertical_rows[y];
    for (std::size_t x = 0; x < kFrameWidth; ++x) {
      for (std::size_t channel = 0; channel < kFrameChannels; ++channel) {
        std::int64_t value = kResampleHalf;
        for (std::size_t index = 0; index < row.weights.size(); ++index) {
          const std::size_t source_y = row.first + index;
          value += static_cast<std::int64_t>(row.weights[index]) *
            horizontal[(source_y * kFrameWidth + x) * kFrameChannels + channel];
        }
        result[(y * kFrameWidth + x) * kFrameChannels + channel] = ClipFixed(value);
      }
    }
  }
  return result;
}

}  // namespace

ImageConversionResult ConvertImageToRgb(const ImageBufferView & input, RgbFrame * output)
{
  if (output == nullptr || input.data == nullptr) {
    return ImageConversionResult::kInvalidPointer;
  }
  if (input.width == 0 || input.height == 0 ||
    input.width > std::numeric_limits<std::size_t>::max() / kFrameChannels)
  {
    return ImageConversionResult::kInvalidDimensions;
  }
  if (input.encoding != "rgb8" && input.encoding != "bgr8") {
    return ImageConversionResult::kUnsupportedEncoding;
  }
  const std::size_t source_row_bytes = input.width * kFrameChannels;
  if (input.step < source_row_bytes) {
    return ImageConversionResult::kInvalidStep;
  }
  if (input.height > std::numeric_limits<std::size_t>::max() / input.step ||
    input.size < input.step * input.height)
  {
    return ImageConversionResult::kShortBuffer;
  }

  output->width = kFrameWidth;
  output->height = kFrameHeight;
  output->stride = kFrameStride;
  output->stamp_sec = input.stamp_sec;
  std::vector<std::uint8_t> rgb_source(input.width * input.height * kFrameChannels);
  for (std::size_t row = 0; row < input.height; ++row) {
    const auto * source_row = input.data + row * input.step;
    auto * destination_row = rgb_source.data() + row * source_row_bytes;
    if (input.encoding == "rgb8") {
      std::copy_n(source_row, source_row_bytes, destination_row);
    } else {
      for (std::size_t column = 0; column < input.width; ++column) {
        destination_row[column * 3] = source_row[column * 3 + 2];
        destination_row[column * 3 + 1] = source_row[column * 3 + 1];
        destination_row[column * 3 + 2] = source_row[column * 3];
      }
    }
  }
  output->rgb = input.width == kFrameWidth && input.height == kFrameHeight ?
    std::move(rgb_source) : ResizeBicubicRgb(rgb_source, input.width, input.height);
  return ImageConversionResult::kSuccess;
}

const char * ToString(ImageConversionResult result)
{
  switch (result) {
    case ImageConversionResult::kSuccess: return "success";
    case ImageConversionResult::kInvalidDimensions: return "invalid_dimensions";
    case ImageConversionResult::kUnsupportedEncoding: return "unsupported_encoding";
    case ImageConversionResult::kInvalidStep: return "invalid_step";
    case ImageConversionResult::kShortBuffer: return "short_buffer";
    case ImageConversionResult::kInvalidPointer: return "invalid_pointer";
  }
  return "unknown";
}

}  // namespace robottrack_runtime
