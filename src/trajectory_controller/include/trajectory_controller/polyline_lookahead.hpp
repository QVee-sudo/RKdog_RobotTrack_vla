#pragma once

#include <cstddef>
#include <vector>

namespace trajectory_controller
{

struct PlanarPoint
{
  double x{0.0};
  double y{0.0};
};

struct PolylineLookaheadResult
{
  PlanarPoint projection;
  PlanarPoint target;
  double progress_m{0.0};
  double target_progress_m{0.0};
  double total_length_m{0.0};
  double cross_track_error_m{0.0};
  std::size_t projection_segment{0U};
  std::size_t target_segment{0U};
};

class PolylineLookaheadTracker
{
public:
  bool SetPath(const std::vector<PlanarPoint> & points, const PlanarPoint & robot);
  bool Compute(
    const PlanarPoint & robot, double lookahead_m, PolylineLookaheadResult * result);
  void Reset();

  bool HasPath() const;
  double Progress() const;

private:
  bool ProjectForward(
    const PlanarPoint & robot, double minimum_progress_m, PlanarPoint * projection,
    double * progress_m, std::size_t * segment, double * distance_m) const;
  bool SampleAt(double progress_m, PlanarPoint * point, std::size_t * segment) const;

  std::vector<PlanarPoint> points_;
  std::vector<double> cumulative_lengths_;
  double progress_m_{0.0};
};

bool ComputeAdaptiveLookahead(
  double speed_mps, double minimum_m, double maximum_m, double time_gain_sec,
  double * lookahead_m);

}  // namespace trajectory_controller
