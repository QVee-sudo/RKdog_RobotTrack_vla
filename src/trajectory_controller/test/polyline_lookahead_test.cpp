#include "trajectory_controller/polyline_lookahead.hpp"

#include <cmath>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace tc = trajectory_controller;

namespace
{

void Expect(bool condition, const std::string & message)
{
  if (!condition) {
    throw std::runtime_error(message);
  }
}

void ExpectNear(double actual, double expected, double tolerance, const std::string & message)
{
  if (!std::isfinite(actual) || std::fabs(actual - expected) > tolerance) {
    throw std::runtime_error(
            message + ": expected " + std::to_string(expected) +
            ", got " + std::to_string(actual));
  }
}

// AC-301: an overshot waypoint must advance progress, and later odom jitter must not regress it.
void TestAc301OvershootAndMonotonicProgress()
{
  tc::PolylineLookaheadTracker tracker;
  const std::vector<tc::PlanarPoint> path{{0.0, 0.0}, {1.0, 0.0}, {2.0, 0.0}, {3.0, 0.0}};
  tc::PolylineLookaheadResult result;

  Expect(tracker.SetPath(path, {1.6, 0.2}), "valid path rejected");
  Expect(tracker.Compute({1.6, 0.2}, 0.5, &result), "initial projection failed");
  ExpectNear(result.progress_m, 1.6, 1e-9, "overshot progress incorrect");
  ExpectNear(result.target.x, 2.1, 1e-9, "overshot lookahead target incorrect");

  Expect(tracker.Compute({1.2, 0.0}, 0.5, &result), "backward odom sample failed");
  ExpectNear(result.progress_m, 1.6, 1e-9, "progress regressed after odom jitter");
  ExpectNear(result.target.x, 2.1, 1e-9, "target regressed after odom jitter");

  Expect(tracker.Compute({2.4, 0.0}, 0.5, &result), "forward update failed");
  ExpectNear(result.progress_m, 2.4, 1e-9, "forward progress incorrect");
  ExpectNear(result.target.x, 2.9, 1e-9, "forward target incorrect");
}

// AC-302: target selection is continuous by arc length across non-uniform segments.
void TestAc302ContinuousInterpolationAndEndClamp()
{
  tc::PolylineLookaheadTracker tracker;
  const std::vector<tc::PlanarPoint> path{
    {0.0, 0.0}, {0.1, 0.0}, {0.4, 0.0}, {0.4, 0.6}};
  tc::PolylineLookaheadResult result;

  Expect(tracker.SetPath(path, {0.05, 0.0}), "non-uniform path rejected");
  Expect(tracker.Compute({0.05, 0.0}, 0.2, &result), "first interpolation failed");
  ExpectNear(result.target.x, 0.25, 1e-9, "target did not interpolate inside segment");
  ExpectNear(result.target.y, 0.0, 1e-9, "straight segment target y incorrect");

  Expect(tracker.Compute({0.35, 0.0}, 0.2, &result), "corner interpolation failed");
  ExpectNear(result.progress_m, 0.35, 1e-9, "corner progress incorrect");
  ExpectNear(result.target.x, 0.4, 1e-9, "corner target x incorrect");
  ExpectNear(result.target.y, 0.15, 1e-9, "target did not continue into next segment");

  Expect(tracker.Compute({0.4, 0.55}, 0.2, &result), "end projection failed");
  ExpectNear(result.target_progress_m, result.total_length_m, 1e-9, "target did not clamp to end");
  ExpectNear(result.target.x, 0.4, 1e-9, "end target x incorrect");
  ExpectNear(result.target.y, 0.6, 1e-9, "end target y incorrect");
}

// AC-303: a replacement trajectory starts from the compensated robot projection, not P0.
void TestAc303ReplacementPathStartsAtCurrentProjection()
{
  tc::PolylineLookaheadTracker tracker;
  tc::PolylineLookaheadResult result;
  const std::vector<tc::PlanarPoint> first{{0.0, 0.0}, {1.0, 0.0}, {2.0, 0.0}};
  const std::vector<tc::PlanarPoint> replacement{{0.0, 0.0}, {0.0, 1.0}, {0.0, 2.0}};

  Expect(tracker.SetPath(first, {1.5, 0.0}), "first path rejected");
  Expect(tracker.Compute({1.5, 0.0}, 0.25, &result), "first path projection failed");
  ExpectNear(result.progress_m, 1.5, 1e-9, "first path restarted at P0");

  Expect(tracker.SetPath(replacement, {0.0, 1.4}), "replacement path rejected");
  Expect(tracker.Compute({0.0, 1.4}, 0.25, &result), "replacement projection failed");
  ExpectNear(result.progress_m, 1.4, 1e-9, "replacement path restarted at P0");
  ExpectNear(result.target.y, 1.65, 1e-9, "replacement target did not start ahead of robot");
}

// AC-304: malformed geometry, pose and lookahead configuration fail closed.
void TestAc304InvalidInputsFailClosed()
{
  tc::PolylineLookaheadTracker tracker;
  const double nan = std::numeric_limits<double>::quiet_NaN();
  tc::PolylineLookaheadResult result;
  double lookahead = 0.0;

  Expect(!tracker.SetPath({{0.0, 0.0}}, {0.0, 0.0}), "one-point path accepted");
  Expect(!tracker.SetPath({{0.0, 0.0}, {0.0, 0.0}}, {0.0, 0.0}), "zero-length path accepted");
  Expect(!tracker.SetPath({{0.0, 0.0}, {nan, 1.0}}, {0.0, 0.0}), "NaN path accepted");
  Expect(!tracker.HasPath(), "invalid path left tracker initialized");

  Expect(tracker.SetPath({{0.0, 0.0}, {1.0, 0.0}}, {0.2, 0.0}), "valid path rejected");
  const double prior_progress = tracker.Progress();
  Expect(!tracker.Compute({nan, 0.0}, 0.2, &result), "NaN robot pose accepted");
  Expect(!tracker.Compute({0.2, 0.0}, 0.0, &result), "zero lookahead accepted");
  Expect(!tracker.Compute({0.2, 0.0}, 0.2, nullptr), "null output accepted");
  ExpectNear(tracker.Progress(), prior_progress, 1e-12, "invalid compute changed progress");

  Expect(
    tc::ComputeAdaptiveLookahead(0.1, 0.1, 0.2, 0.5, &lookahead),
    "valid adaptive lookahead rejected");
  ExpectNear(lookahead, 0.15, 1e-12, "adaptive lookahead incorrect");
  Expect(
    tc::ComputeAdaptiveLookahead(-0.1, 0.1, 0.2, 0.5, &lookahead),
    "negative speed magnitude rejected");
  ExpectNear(lookahead, 0.15, 1e-12, "negative speed magnitude handled incorrectly");
  Expect(
    tc::ComputeAdaptiveLookahead(1.0, 0.1, 0.2, 0.5, &lookahead),
    "clamped adaptive lookahead rejected");
  ExpectNear(lookahead, 0.2, 1e-12, "adaptive lookahead max clamp incorrect");
  Expect(
    !tc::ComputeAdaptiveLookahead(0.1, 0.3, 0.2, 0.5, &lookahead),
    "inverted lookahead bounds accepted");
}

}  // namespace

int main()
{
  const std::vector<std::pair<std::string, std::function<void()>>> tests{
    {"AC-301 overshoot and monotonic progress", TestAc301OvershootAndMonotonicProgress},
    {"AC-302 continuous interpolation and end clamp", TestAc302ContinuousInterpolationAndEndClamp},
    {"AC-303 replacement path projection", TestAc303ReplacementPathStartsAtCurrentProjection},
    {"AC-304 invalid inputs fail closed", TestAc304InvalidInputsFailClosed},
  };

  int failures = 0;
  for (const auto & test : tests) {
    try {
      test.second();
      std::cout << "[PASS] " << test.first << '\n';
    } catch (const std::exception & error) {
      ++failures;
      std::cerr << "[FAIL] " << test.first << ": " << error.what() << '\n';
    }
  }
  std::cout << tests.size() - static_cast<std::size_t>(failures) << "/" << tests.size()
            << " test(s) passed\n";
  return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
