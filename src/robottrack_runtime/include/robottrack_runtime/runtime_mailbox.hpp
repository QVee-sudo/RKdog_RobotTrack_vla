#ifndef ROBOTTRACK_RUNTIME__RUNTIME_MAILBOX_HPP_
#define ROBOTTRACK_RUNTIME__RUNTIME_MAILBOX_HPP_

#include "robottrack_runtime/engine.hpp"

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>

namespace robottrack_runtime
{

struct InstructionCommand
{
  std::uint64_t version{0};
  std::string text;
};

class RuntimeMailbox
{
public:
  bool SubmitFrame(RgbFrame frame);
  void SubmitInstruction(InstructionCommand instruction);
  bool TryTakeFrame(RgbFrame * frame);
  bool WaitTake(
    std::optional<InstructionCommand> * instruction,
    std::optional<RgbFrame> * frame);
  void Stop();
  std::uint64_t ReplacedFrames() const;

private:
  mutable std::mutex mutex_;
  std::condition_variable condition_;
  std::optional<RgbFrame> frame_;
  std::optional<InstructionCommand> instruction_;
  std::uint64_t replaced_frames_{0};
  bool stopped_{false};
};

}  // namespace robottrack_runtime

#endif  // ROBOTTRACK_RUNTIME__RUNTIME_MAILBOX_HPP_
