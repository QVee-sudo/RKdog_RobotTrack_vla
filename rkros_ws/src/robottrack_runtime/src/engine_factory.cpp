#include "robottrack_runtime/engine_factory.hpp"

#include <stdexcept>

#if defined(ROBOTTRACK_RUNTIME_WITH_RKNN)
#include "robottrack_runtime/rknn_engine.hpp"
#endif

namespace robottrack_runtime
{
namespace
{

class UnavailableRknnEngine final : public InferenceEngine
{
public:
  EngineResult SetInstruction(
    std::uint64_t, const std::string &, std::string * error) override
  {
    SetError(error);
    return EngineResult::kUnavailable;
  }

  EngineResult Infer(
    const RgbFrame &, EngineTrajectory *, std::string * error) override
  {
    SetError(error);
    return EngineResult::kUnavailable;
  }

  void ResetHistory() override {}
  std::string Name() const override {return "rknn_unavailable";}

private:
  static void SetError(std::string * error)
  {
    if (error != nullptr) {
      *error = "RKNN backend unavailable: real engine is not linked in this host build";
    }
  }
};

}  // namespace

std::unique_ptr<InferenceEngine> CreateEngine(const EngineFactoryConfig & config)
{
  if (config.backend == "mock") {
    return std::make_unique<MockEngine>(config.mock);
  }
  if (config.backend == "rknn") {
#if defined(ROBOTTRACK_RUNTIME_WITH_RKNN)
    return CreateRknnEngine(config.rknn);
#else
    return std::make_unique<UnavailableRknnEngine>();
#endif
  }
  throw std::invalid_argument("unknown engine backend: " + config.backend);
}

}  // namespace robottrack_runtime
