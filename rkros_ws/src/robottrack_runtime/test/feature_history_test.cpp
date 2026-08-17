#include "robottrack_runtime/feature_history.hpp"

#include <iostream>
#include <stdexcept>
#include <vector>

namespace
{

bool Expect(bool condition, const char * message)
{
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
  }
  return condition;
}

bool TestEmptyAndPadding()
{
  robottrack_runtime::FeatureHistory<int> history(3, 2);
  bool ok = true;
  ok &= Expect(history.Pack({1, 2}) == std::vector<int>({1, 2, 1, 2, 1, 2}),
    "empty history must repeat current coarse features");
  history.Commit({1, 2});
  ok &= Expect(history.Pack({9, 9}) == std::vector<int>({1, 2, 1, 2, 9, 9}),
    "one prior frame and the current frame must be packed together");
  ok &= Expect(history.Size() == 1, "packing must not commit the current frame");
  history.Commit({3, 4});
  ok &= Expect(history.Pack({9, 9}) == std::vector<int>({1, 2, 3, 4, 9, 9}),
    "committed frames and the current frame must remain chronological");
  return ok;
}

bool TestEvictionAndReset()
{
  robottrack_runtime::FeatureHistory<int> history(3, 1);
  history.Commit({1});
  history.Commit({2});
  history.Commit({3});
  history.Commit({4});
  bool ok = true;
  ok &= Expect(history.Size() == 3, "history must remain bounded");
  ok &= Expect(history.Pack({9}) == std::vector<int>({3, 4, 9}),
    "the transient window must evict its oldest frame to include current");
  ok &= Expect(history.Size() == 3, "transient eviction must not mutate committed history");
  history.Reset();
  ok &= Expect(history.Size() == 0, "reset must clear history");
  ok &= Expect(history.Pack({9}) == std::vector<int>({9, 9, 9}),
    "reset history must restore current-frame fallback");
  return ok;
}

bool TestThirtyOneFrameBoundaryAndInvalidInput()
{
  robottrack_runtime::FeatureHistory<int> history(31, 1);
  for (int value = 0; value < 32; ++value) {
    history.Commit({value});
  }
  const auto packed = history.Pack({99});
  bool ok = true;
  ok &= Expect(history.Size() == 31, "31-frame contract must remain bounded at 31");
  ok &= Expect(packed.front() == 2 && packed.back() == 99,
    "current frame must join the newest 30 committed frames");
  try {
    robottrack_runtime::FeatureHistory<int> invalid(2, 2);
    (void)invalid.Pack({1});
    ok &= Expect(false, "invalid feature size must throw");
  } catch (const std::invalid_argument &) {
  }
  return ok;
}

}  // namespace

int main()
{
  int failed = 0;
  failed += TestEmptyAndPadding() ? 0 : 1;
  failed += TestEvictionAndReset() ? 0 : 1;
  failed += TestThirtyOneFrameBoundaryAndInvalidInput() ? 0 : 1;
  if (failed == 0) {
    std::cout << "3 feature history tests passed\n";
  }
  return failed == 0 ? 0 : 1;
}
