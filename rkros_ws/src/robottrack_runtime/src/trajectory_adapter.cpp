#include "robottrack_runtime/trajectory_adapter.hpp"

#include <cmath>

namespace robottrack_runtime
{
namespace
{

double NormalizeAngle(double angle)
{
  return std::atan2(std::sin(angle), std::cos(angle));
}

}  // namespace

EngineTrajectory DecodeRelativeTrajectory(const std::array<float, 24> & raw)
{
  EngineTrajectory result;
  const double origin_x = raw[0];
  const double origin_y = raw[1];
  const double origin_yaw = raw[2];
  const double cosine = std::cos(origin_yaw);
  const double sine = std::sin(origin_yaw);
  for (std::size_t point = 0; point < result.points.size(); ++point) {
    const double delta_x = static_cast<double>(raw[point * 3]) - origin_x;
    const double delta_y = static_cast<double>(raw[point * 3 + 1]) - origin_y;
    result.points[point].x = cosine * delta_x + sine * delta_y;
    result.points[point].y = -sine * delta_x + cosine * delta_y;
    result.points[point].yaw = NormalizeAngle(
      static_cast<double>(raw[point * 3 + 2]) - origin_yaw);
  }
  return result;
}

}  // namespace robottrack_runtime
