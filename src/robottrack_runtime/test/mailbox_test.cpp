#include "robottrack_runtime/runtime_mailbox.hpp"

#include <iostream>

namespace
{

using robottrack_runtime::RgbFrame;
using robottrack_runtime::RuntimeMailbox;

bool TestAc103LatestFrameReplacement()
{
  RuntimeMailbox mailbox;
  RgbFrame first;
  first.stamp_sec = 1.0;
  RgbFrame second;
  second.stamp_sec = 2.0;
  RgbFrame output;

  const bool first_replaced = mailbox.SubmitFrame(std::move(first));
  const bool second_replaced = mailbox.SubmitFrame(std::move(second));
  const bool taken = mailbox.TryTakeFrame(&output);
  const bool empty_after_take = !mailbox.TryTakeFrame(&output);
  const bool ok = !first_replaced && second_replaced && taken &&
    output.stamp_sec == 2.0 && empty_after_take && mailbox.ReplacedFrames() == 1;
  if (!ok) {
    std::cerr << "FAIL: AC-103 mailbox must retain only the latest pending frame\n";
  }
  return ok;
}

}  // namespace

int main()
{
  const bool ok = TestAc103LatestFrameReplacement();
  if (ok) {
    std::cout << "1 mailbox test passed\n";
  }
  return ok ? 0 : 1;
}
