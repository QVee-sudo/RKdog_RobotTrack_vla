#ifndef ROBOTTRACK_RUNTIME__IMAGE_ADAPTER_HPP_
#define ROBOTTRACK_RUNTIME__IMAGE_ADAPTER_HPP_

#include "robottrack_runtime/engine.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace robottrack_runtime
{

struct ImageBufferView
{
  std::size_t width{0};
  std::size_t height{0};
  std::size_t step{0};
  std::string encoding;
  const std::uint8_t * data{nullptr};
  std::size_t size{0};
  double stamp_sec{0.0};
};

enum class ImageConversionResult
{
  kSuccess,
  kInvalidDimensions,
  kUnsupportedEncoding,
  kInvalidStep,
  kShortBuffer,
  kInvalidPointer,
};

ImageConversionResult ConvertImageToRgb(const ImageBufferView & input, RgbFrame * output);
const char * ToString(ImageConversionResult result);

}  // namespace robottrack_runtime

#endif  // ROBOTTRACK_RUNTIME__IMAGE_ADAPTER_HPP_
