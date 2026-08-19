#ifndef ROBOTTRACK_RUNTIME__TRAJECTORY_ADAPTER_HPP_
#define ROBOTTRACK_RUNTIME__TRAJECTORY_ADAPTER_HPP_

#include "robottrack_runtime/engine.hpp"

#include <array>

namespace robottrack_runtime
{

EngineTrajectory DecodeRelativeTrajectory(const std::array<float, 24> & raw);

}  // namespace robottrack_runtime

#endif  // ROBOTTRACK_RUNTIME__TRAJECTORY_ADAPTER_HPP_
