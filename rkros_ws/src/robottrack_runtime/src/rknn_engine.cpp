#include "robottrack_runtime/rknn_engine.hpp"
#include "robottrack_runtime/trajectory_adapter.hpp"

#include "robot_track_engine.h"

#include <stdexcept>
#include <string>

namespace robottrack_runtime
{
namespace
{

class RknnEngine final : public InferenceEngine
{
public:
  explicit RknnEngine(const RknnEngineConfig & config)
  : engine_(ToVendorConfig(config))
  {
  }

  EngineResult SetInstruction(
    std::uint64_t version, const std::string & text, std::string * error) override
  {
    return engine_.SetInstruction(version, text, error) ?
           EngineResult::kSuccess : EngineResult::kFailure;
  }

  EngineResult Infer(
    const RgbFrame & frame, EngineTrajectory * trajectory, std::string * error) override
  {
    if (trajectory == nullptr) {
      if (error != nullptr) {
        *error = "trajectory output is null";
      }
      return EngineResult::kFailure;
    }
    minicpm_robot_track::RgbFrameView view;
    view.data = frame.rgb.empty() ? nullptr : frame.rgb.data();
    view.size = frame.rgb.size();
    view.width = frame.width;
    view.height = frame.height;
    view.stride = frame.stride;
    std::array<float, 24> output{};
    if (!engine_.Infer(view, &output, error)) {
      return EngineResult::kFailure;
    }
    *trajectory = DecodeRelativeTrajectory(output);
    return EngineResult::kSuccess;
  }

  void ResetHistory() override {engine_.ResetHistory();}
  std::string Name() const override {return "rknn";}

private:
  static minicpm_robot_track::EngineConfig ToVendorConfig(
    const RknnEngineConfig & config)
  {
    minicpm_robot_track::EngineConfig result;
    result.model_dir = config.model_dir;
    result.policy_dir = config.policy_dir;
    result.dino_core_mask = config.dino_core_mask;
    result.siglip_core_mask = config.siglip_core_mask;
    result.policy_core_mask = config.policy_core_mask;
    return result;
  }

  minicpm_robot_track::RobotTrackEngine engine_;
};

}  // namespace

std::unique_ptr<InferenceEngine> CreateRknnEngine(const RknnEngineConfig & config)
{
  std::string error;
  if (!ValidateRknnAssets(config, &error)) {
    throw std::invalid_argument("invalid RKNN assets: " + error);
  }
  return std::make_unique<RknnEngine>(config);
}

}  // namespace robottrack_runtime
