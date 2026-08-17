#ifndef ROBOTTRACK_RUNTIME__RKNN_ASSETS_HPP_
#define ROBOTTRACK_RUNTIME__RKNN_ASSETS_HPP_

#include <cstdint>
#include <string>

namespace robottrack_runtime
{

struct RknnEngineConfig
{
  std::string model_dir;
  std::string policy_dir;
  std::uint32_t dino_core_mask{0xffU};
  std::uint32_t siglip_core_mask{0xffU};
  std::uint32_t policy_core_mask{0xffU};
};

bool ValidateRknnAssets(const RknnEngineConfig & config, std::string * error);

}  // namespace robottrack_runtime

#endif  // ROBOTTRACK_RUNTIME__RKNN_ASSETS_HPP_
