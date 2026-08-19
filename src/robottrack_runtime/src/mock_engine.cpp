#include "robottrack_runtime/mock_engine.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <thread>

namespace robottrack_runtime
{

MockEngine::MockEngine(MockEngineConfig config)
: config_(config)
{
  if (!std::isfinite(config_.point_spacing_m) || config_.point_spacing_m <= 0.0) {
    throw std::invalid_argument("mock point spacing must be finite and positive");
  }
}

EngineResult MockEngine::SetInstruction(
  std::uint64_t version, const std::string & text, std::string * error)
{
  if (version == 0 || text.empty()) {
    if (error != nullptr) {
      *error = "invalid mock instruction";
    }
    return EngineResult::kFailure;
  }
  instruction_version_ = version;
  instruction_text_ = text;
  return EngineResult::kSuccess;
}

EngineResult MockEngine::Infer(
  const RgbFrame &, EngineTrajectory * trajectory, std::string * error)
{
  if (trajectory == nullptr || instruction_version_ == 0) {
    if (error != nullptr) {
      *error = "mock engine is not ready";
    }
    return EngineResult::kFailure;
  }
  if (config_.delay_ms > 0) {
    std::this_thread::sleep_for(std::chrono::milliseconds(config_.delay_ms));
  }
  if (config_.fault_mode == MockFaultMode::kFailure) {
    if (error != nullptr) {
      *error = "injected mock inference failure";
    }
    return EngineResult::kFailure;
  }

  for (std::size_t i = 0; i < trajectory->points.size(); ++i) {
    trajectory->points[i].x = config_.point_spacing_m * static_cast<double>(i);
    trajectory->points[i].y = 0.0;
    trajectory->points[i].yaw = 0.0;
  }
  if (config_.fault_mode == MockFaultMode::kNonFinite) {
    trajectory->points[3].x = std::numeric_limits<double>::infinity();
    return EngineResult::kSuccess;
  }
  if (config_.fault_mode == MockFaultMode::kBadOrigin) {
    trajectory->points[0].x = config_.point_spacing_m;
    return EngineResult::kSuccess;
  }
  history_size_ = std::min<std::size_t>(31, history_size_ + 1);
  return EngineResult::kSuccess;
}

void MockEngine::ResetHistory() {history_size_ = 0;}
std::string MockEngine::Name() const {return "mock";}
std::size_t MockEngine::HistorySize() const {return history_size_;}

MockFaultMode ParseMockFaultMode(const std::string & value)
{
  if (value == "none") {return MockFaultMode::kNone;}
  if (value == "failure") {return MockFaultMode::kFailure;}
  if (value == "non_finite") {return MockFaultMode::kNonFinite;}
  if (value == "bad_origin") {return MockFaultMode::kBadOrigin;}
  throw std::invalid_argument("unknown mock fault mode: " + value);
}

}  // namespace robottrack_runtime
