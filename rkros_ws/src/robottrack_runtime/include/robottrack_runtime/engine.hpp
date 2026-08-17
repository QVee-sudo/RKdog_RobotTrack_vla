#ifndef ROBOTTRACK_RUNTIME__ENGINE_HPP_
#define ROBOTTRACK_RUNTIME__ENGINE_HPP_

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace robottrack_runtime
{

constexpr std::size_t kFrameWidth = 384;
constexpr std::size_t kFrameHeight = 384;
constexpr std::size_t kFrameChannels = 3;
constexpr std::size_t kFrameStride = kFrameWidth * kFrameChannels;
constexpr std::size_t kFrameBytes = kFrameHeight * kFrameStride;
constexpr std::size_t kTrajectoryPoints = 8;

struct RgbFrame
{
  std::vector<std::uint8_t> rgb;
  std::size_t width{0};
  std::size_t height{0};
  std::size_t stride{0};
  double stamp_sec{0.0};
};

struct EngineTrajectoryPoint
{
  double x{0.0};
  double y{0.0};
  double yaw{0.0};
};

struct EngineTrajectory
{
  std::array<EngineTrajectoryPoint, kTrajectoryPoints> points{};
};

enum class EngineResult
{
  kSuccess,
  kUnavailable,
  kFailure,
};

class InferenceEngine
{
public:
  virtual ~InferenceEngine() = default;

  virtual EngineResult SetInstruction(
    std::uint64_t version,
    const std::string & text,
    std::string * error) = 0;
  virtual EngineResult Infer(
    const RgbFrame & frame,
    EngineTrajectory * trajectory,
    std::string * error) = 0;
  virtual void ResetHistory() = 0;
  virtual std::string Name() const = 0;
};

}  // namespace robottrack_runtime

#endif  // ROBOTTRACK_RUNTIME__ENGINE_HPP_
