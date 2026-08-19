#ifndef ROBOTTRACK_RUNTIME__ENGINE_FACTORY_HPP_
#define ROBOTTRACK_RUNTIME__ENGINE_FACTORY_HPP_

#include "robottrack_runtime/engine.hpp"
#include "robottrack_runtime/mock_engine.hpp"
#include "robottrack_runtime/rknn_assets.hpp"

#include <memory>
#include <string>

namespace robottrack_runtime
{

struct EngineFactoryConfig
{
  std::string backend{"rknn"};
  MockEngineConfig mock{};
  RknnEngineConfig rknn{};
};

std::unique_ptr<InferenceEngine> CreateEngine(const EngineFactoryConfig & config);

}  // namespace robottrack_runtime

#endif  // ROBOTTRACK_RUNTIME__ENGINE_FACTORY_HPP_
