#include "trajectory_controller/polyline_lookahead.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace trajectory_controller
{
namespace
{

constexpr double kGeometryEpsilon = 1e-12;
constexpr double kComparisonTolerance = 1e-12;

bool IsFinite(const PlanarPoint & point)
{
  return std::isfinite(point.x) && std::isfinite(point.y);
}

PlanarPoint Interpolate(const PlanarPoint & start, const PlanarPoint & end, double ratio)
{
  return {
    start.x + ratio * (end.x - start.x),
    start.y + ratio * (end.y - start.y)};
}

}  // namespace

bool PolylineLookaheadTracker::SetPath(
  const std::vector<PlanarPoint> & points, const PlanarPoint & robot)
{
  Reset();
  if (points.size() < 2U || !IsFinite(robot)) {
    return false;
  }

  std::vector<double> cumulative(points.size(), 0.0);
  for (std::size_t index = 0U; index < points.size(); ++index) {
    if (!IsFinite(points[index])) {
      return false;
    }
    if (index == 0U) {
      continue;
    }
    const double segment_length = std::hypot(
      points[index].x - points[index - 1U].x,
      points[index].y - points[index - 1U].y);
    if (!std::isfinite(segment_length)) {
      return false;
    }
    cumulative[index] = cumulative[index - 1U] + segment_length;
  }
  if (cumulative.back() <= kGeometryEpsilon) {
    return false;
  }

  points_ = points;
  cumulative_lengths_ = std::move(cumulative);

  PlanarPoint projection;
  std::size_t segment = 0U;
  double projected_progress = 0.0;
  double distance = 0.0;
  if (!ProjectForward(
      robot, 0.0, &projection, &projected_progress, &segment, &distance))
  {
    Reset();
    return false;
  }
  progress_m_ = projected_progress;
  return true;
}

bool PolylineLookaheadTracker::Compute(
  const PlanarPoint & robot, double lookahead_m, PolylineLookaheadResult * result)
{
  if (!HasPath() || !IsFinite(robot) || !std::isfinite(lookahead_m) ||
    lookahead_m <= 0.0 || result == nullptr)
  {
    return false;
  }

  PlanarPoint projection;
  std::size_t projection_segment = 0U;
  double projected_progress = 0.0;
  double cross_track_error = 0.0;
  if (!ProjectForward(
      robot, progress_m_, &projection, &projected_progress, &projection_segment,
      &cross_track_error))
  {
    return false;
  }

  const double next_progress = std::max(progress_m_, projected_progress);
  const double total_length = cumulative_lengths_.back();
  const double target_progress = std::min(total_length, next_progress + lookahead_m);
  PlanarPoint target;
  std::size_t target_segment = 0U;
  if (!SampleAt(target_progress, &target, &target_segment) || !IsFinite(target)) {
    return false;
  }

  PolylineLookaheadResult candidate;
  candidate.projection = projection;
  candidate.target = target;
  candidate.progress_m = next_progress;
  candidate.target_progress_m = target_progress;
  candidate.total_length_m = total_length;
  candidate.cross_track_error_m = cross_track_error;
  candidate.projection_segment = projection_segment;
  candidate.target_segment = target_segment;
  *result = candidate;
  progress_m_ = next_progress;
  return true;
}

void PolylineLookaheadTracker::Reset()
{
  points_.clear();
  cumulative_lengths_.clear();
  progress_m_ = 0.0;
}

bool PolylineLookaheadTracker::HasPath() const
{
  return points_.size() >= 2U && cumulative_lengths_.size() == points_.size() &&
         cumulative_lengths_.back() > kGeometryEpsilon;
}

double PolylineLookaheadTracker::Progress() const
{
  return progress_m_;
}

bool PolylineLookaheadTracker::ProjectForward(
  const PlanarPoint & robot, double minimum_progress_m, PlanarPoint * projection,
  double * progress_m, std::size_t * segment, double * distance_m) const
{
  if (!HasPath() || !IsFinite(robot) || !std::isfinite(minimum_progress_m) ||
    projection == nullptr || progress_m == nullptr || segment == nullptr || distance_m == nullptr)
  {
    return false;
  }

  bool found = false;
  double best_distance_squared = std::numeric_limits<double>::infinity();
  double best_progress = 0.0;
  PlanarPoint best_projection;
  std::size_t best_segment = 0U;

  for (std::size_t index = 0U; index + 1U < points_.size(); ++index) {
    const double segment_start = cumulative_lengths_[index];
    const double segment_end = cumulative_lengths_[index + 1U];
    const double segment_length = segment_end - segment_start;
    if (segment_length <= kGeometryEpsilon ||
      segment_end + kComparisonTolerance < minimum_progress_m)
    {
      continue;
    }

    const double dx = points_[index + 1U].x - points_[index].x;
    const double dy = points_[index + 1U].y - points_[index].y;
    const double length_squared = dx * dx + dy * dy;
    double ratio = ((robot.x - points_[index].x) * dx +
      (robot.y - points_[index].y) * dy) / length_squared;
    const double minimum_ratio = std::clamp(
      (minimum_progress_m - segment_start) / segment_length, 0.0, 1.0);
    ratio = std::clamp(ratio, minimum_ratio, 1.0);

    const PlanarPoint candidate = Interpolate(points_[index], points_[index + 1U], ratio);
    const double candidate_progress = segment_start + ratio * segment_length;
    const double distance_squared =
      (candidate.x - robot.x) * (candidate.x - robot.x) +
      (candidate.y - robot.y) * (candidate.y - robot.y);
    const bool closer = distance_squared < best_distance_squared - kComparisonTolerance;
    const bool equal_but_earlier =
      std::fabs(distance_squared - best_distance_squared) <= kComparisonTolerance &&
      candidate_progress < best_progress;
    if (!found || closer || equal_but_earlier) {
      found = true;
      best_distance_squared = distance_squared;
      best_progress = candidate_progress;
      best_projection = candidate;
      best_segment = index;
    }
  }

  if (!found || !std::isfinite(best_distance_squared) || best_distance_squared < 0.0) {
    return false;
  }
  *projection = best_projection;
  *progress_m = best_progress;
  *segment = best_segment;
  *distance_m = std::sqrt(best_distance_squared);
  return std::isfinite(*distance_m);
}

bool PolylineLookaheadTracker::SampleAt(
  double progress_m, PlanarPoint * point, std::size_t * segment) const
{
  if (!HasPath() || !std::isfinite(progress_m) || point == nullptr || segment == nullptr) {
    return false;
  }
  const double clamped_progress = std::clamp(progress_m, 0.0, cumulative_lengths_.back());
  for (std::size_t index = 0U; index + 1U < points_.size(); ++index) {
    const double start = cumulative_lengths_[index];
    const double end = cumulative_lengths_[index + 1U];
    const double length = end - start;
    if (length <= kGeometryEpsilon || clamped_progress > end + kComparisonTolerance) {
      continue;
    }
    const double ratio = std::clamp((clamped_progress - start) / length, 0.0, 1.0);
    *point = Interpolate(points_[index], points_[index + 1U], ratio);
    *segment = index;
    return IsFinite(*point);
  }
  *point = points_.back();
  *segment = points_.size() - 2U;
  return IsFinite(*point);
}

bool ComputeAdaptiveLookahead(
  double speed_mps, double minimum_m, double maximum_m, double time_gain_sec,
  double * lookahead_m)
{
  if (!std::isfinite(speed_mps) || !std::isfinite(minimum_m) ||
    !std::isfinite(maximum_m) || !std::isfinite(time_gain_sec) || lookahead_m == nullptr ||
    minimum_m <= 0.0 || maximum_m < minimum_m || time_gain_sec < 0.0)
  {
    return false;
  }
  const double candidate = minimum_m + std::fabs(speed_mps) * time_gain_sec;
  *lookahead_m = std::clamp(candidate, minimum_m, maximum_m);
  return std::isfinite(*lookahead_m);
}

}  // namespace trajectory_controller
