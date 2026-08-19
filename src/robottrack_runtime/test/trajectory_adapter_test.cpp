#include "robottrack_runtime/trajectory_adapter.hpp"

#include <array>
#include <cmath>
#include <iostream>

namespace
{

bool Near(double actual, double expected, double tolerance = 1.0e-6)
{
  return std::abs(actual - expected) <= tolerance;
}

bool Expect(bool condition, const char * message)
{
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
  }
  return condition;
}

bool TestAc209NormalizesNoisyOrigin()
{
  std::array<float, 24> raw{};
  raw[0] = -1.7687213e-5F;
  raw[1] = -2.0583463e-4F;
  raw[2] = -3.0737836e-5F;
  raw[3] = 5.9975021e-2F;
  raw[4] = 4.4820239e-3F;
  raw[5] = 9.6960999e-3F;
  const auto decoded = robottrack_runtime::DecodeRelativeTrajectory(raw);
  bool ok = true;
  ok &= Expect(
    decoded.points[0].x == 0.0 && decoded.points[0].y == 0.0 &&
    decoded.points[0].yaw == 0.0,
    "AC-209 P0 must be exactly the trajectory origin");
  ok &= Expect(
    Near(decoded.points[1].x, 0.05999284, 1.0e-5) &&
    Near(decoded.points[1].y, 0.00468970, 1.0e-5) &&
    Near(decoded.points[1].yaw, 0.00972684, 1.0e-5),
    "AC-209 later points must preserve P0-relative rigid geometry");
  return ok;
}

bool TestAc209RotatesIntoOriginFrame()
{
  std::array<float, 24> raw{};
  raw[0] = 2.0F;
  raw[1] = 3.0F;
  raw[2] = static_cast<float>(std::acos(-1.0) / 2.0);
  raw[3] = 2.0F;
  raw[4] = 4.0F;
  raw[5] = static_cast<float>(std::acos(-1.0));
  const auto decoded = robottrack_runtime::DecodeRelativeTrajectory(raw);
  return Expect(
    Near(decoded.points[1].x, 1.0) && Near(decoded.points[1].y, 0.0) &&
    Near(decoded.points[1].yaw, std::acos(-1.0) / 2.0),
    "AC-209 coordinates must rotate by inverse P0 yaw");
}

}  // namespace

int main()
{
  const bool ok = TestAc209NormalizesNoisyOrigin() && TestAc209RotatesIntoOriginFrame();
  if (ok) {
    std::cout << "2 trajectory adapter tests passed\n";
  }
  return ok ? 0 : 1;
}
