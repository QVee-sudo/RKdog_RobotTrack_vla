#include "robottrack_runtime/runtime_mailbox.hpp"

#include <utility>

namespace robottrack_runtime
{

bool RuntimeMailbox::SubmitFrame(RgbFrame frame)
{
  std::lock_guard<std::mutex> lock(mutex_);
  const bool replaced = frame_.has_value();
  if (replaced) {
    ++replaced_frames_;
  }
  frame_ = std::move(frame);
  condition_.notify_one();
  return replaced;
}

void RuntimeMailbox::SubmitInstruction(InstructionCommand instruction)
{
  std::lock_guard<std::mutex> lock(mutex_);
  instruction_ = std::move(instruction);
  condition_.notify_one();
}

bool RuntimeMailbox::TryTakeFrame(RgbFrame * frame)
{
  std::lock_guard<std::mutex> lock(mutex_);
  if (frame == nullptr || !frame_.has_value()) {
    return false;
  }
  *frame = std::move(*frame_);
  frame_.reset();
  return true;
}

bool RuntimeMailbox::WaitTake(
  std::optional<InstructionCommand> * instruction,
  std::optional<RgbFrame> * frame)
{
  std::unique_lock<std::mutex> lock(mutex_);
  condition_.wait(lock, [this]() {
    return stopped_ || instruction_.has_value() || frame_.has_value();
  });
  if (stopped_) {
    return false;
  }
  if (instruction != nullptr) {
    *instruction = std::move(instruction_);
  }
  instruction_.reset();
  if (frame != nullptr) {
    *frame = std::move(frame_);
  }
  frame_.reset();
  return true;
}

void RuntimeMailbox::Stop()
{
  std::lock_guard<std::mutex> lock(mutex_);
  stopped_ = true;
  condition_.notify_all();
}

std::uint64_t RuntimeMailbox::ReplacedFrames() const
{
  std::lock_guard<std::mutex> lock(mutex_);
  return replaced_frames_;
}

}  // namespace robottrack_runtime
