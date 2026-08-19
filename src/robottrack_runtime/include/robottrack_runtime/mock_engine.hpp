#ifndef ROBOTTRACK_RUNTIME__MOCK_ENGINE_HPP_
#define ROBOTTRACK_RUNTIME__MOCK_ENGINE_HPP_

#include "robottrack_runtime/engine.hpp"

#include <cstdint>
#include <string>

namespace robottrack_runtime
{

enum class MockFaultMode
{
  kNone,
  kFailure,
  kNonFinite,
  kBadOrigin,
};

struct MockEngineConfig
{
  MockFaultMode fault_mode{MockFaultMode::kNone};
  std::uint32_t delay_ms{0};
  double point_spacing_m{0.2};
};

class MockEngine final : public InferenceEngine
{
public:
  explicit MockEngine(MockEngineConfig config = {});

  EngineResult SetInstruction(
    std::uint64_t version,
    const std::string & text,
    std::string * error) override;
  EngineResult Infer(
    const RgbFrame & frame,
    EngineTrajectory * trajectory,
    std::string * error) override;
  void ResetHistory() override;
  std::string Name() const override;

  std::size_t HistorySize() const;

private:
  MockEngineConfig config_{};
  std::uint64_t instruction_version_{0};
  std::string instruction_text_;
  std::size_t history_size_{0};
};

MockFaultMode ParseMockFaultMode(const std::string & value);

}  // namespace robottrack_runtime

#endif  // ROBOTTRACK_RUNTIME__MOCK_ENGINE_HPP_
