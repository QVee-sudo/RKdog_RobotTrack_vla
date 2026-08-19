#ifndef ROBOTTRACK_RUNTIME__FEATURE_HISTORY_HPP_
#define ROBOTTRACK_RUNTIME__FEATURE_HISTORY_HPP_

#include <algorithm>
#include <cstddef>
#include <deque>
#include <stdexcept>
#include <vector>

namespace robottrack_runtime
{

template<typename T>
class FeatureHistory
{
public:
  FeatureHistory(std::size_t frame_capacity, std::size_t elements_per_frame)
  : frame_capacity_(frame_capacity), elements_per_frame_(elements_per_frame)
  {
    if (frame_capacity_ == 0 || elements_per_frame_ == 0) {
      throw std::invalid_argument("feature history dimensions must be positive");
    }
  }

  std::vector<T> Pack(const std::vector<T> & current) const
  {
    ValidateFrame(current);
    std::vector<T> packed(frame_capacity_ * elements_per_frame_);
    const std::size_t prior_count =
      std::min(frames_.size(), frame_capacity_ - 1);
    const std::size_t first_prior = frames_.size() - prior_count;
    const std::vector<T> & oldest =
      prior_count == 0 ? current : frames_[first_prior];
    const std::size_t padding = frame_capacity_ - prior_count - 1;
    for (std::size_t slot = 0; slot < padding; ++slot) {
      CopyFrame(oldest, slot, &packed);
    }
    for (std::size_t index = 0; index < prior_count; ++index) {
      CopyFrame(frames_[first_prior + index], padding + index, &packed);
    }
    CopyFrame(current, frame_capacity_ - 1, &packed);
    return packed;
  }

  void Commit(const std::vector<T> & current)
  {
    ValidateFrame(current);
    frames_.push_back(current);
    if (frames_.size() > frame_capacity_) {
      frames_.pop_front();
    }
  }

  void Reset() {frames_.clear();}
  std::size_t Size() const {return frames_.size();}
  std::size_t Capacity() const {return frame_capacity_;}

private:
  void ValidateFrame(const std::vector<T> & frame) const
  {
    if (frame.size() != elements_per_frame_) {
      throw std::invalid_argument("feature frame has an unexpected element count");
    }
  }

  void CopyFrame(
    const std::vector<T> & source, std::size_t slot, std::vector<T> * destination) const
  {
    std::copy(
      source.begin(), source.end(),
      destination->begin() + static_cast<std::ptrdiff_t>(slot * elements_per_frame_));
  }

  std::size_t frame_capacity_;
  std::size_t elements_per_frame_;
  std::deque<std::vector<T>> frames_;
};

}  // namespace robottrack_runtime

#endif  // ROBOTTRACK_RUNTIME__FEATURE_HISTORY_HPP_
