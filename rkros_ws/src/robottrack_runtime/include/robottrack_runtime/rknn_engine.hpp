#ifndef ROBOTTRACK_RUNTIME__RKNN_ENGINE_HPP_
#define ROBOTTRACK_RUNTIME__RKNN_ENGINE_HPP_

#include "robottrack_runtime/engine.hpp"
#include "robottrack_runtime/rknn_assets.hpp"

#include <memory>

namespace robottrack_runtime
{

std::unique_ptr<InferenceEngine> CreateRknnEngine(const RknnEngineConfig & config);

}  // namespace robottrack_runtime

#endif  // ROBOTTRACK_RUNTIME__RKNN_ENGINE_HPP_
