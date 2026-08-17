#include "robottrack_runtime/rknn_assets.hpp"

#include <array>
#include <filesystem>
#include <string>

namespace robottrack_runtime
{
namespace
{

bool IsNonEmptyFile(const std::filesystem::path & path)
{
  std::error_code error;
  return std::filesystem::is_regular_file(path, error) && !error &&
         std::filesystem::file_size(path, error) > 0 && !error;
}

bool ValidateFiles(
  const std::filesystem::path & directory,
  const std::array<const char *, 10> & names,
  std::string * error)
{
  for (const char * name : names) {
    const auto path = directory / name;
    if (!IsNonEmptyFile(path)) {
      if (error != nullptr) {
        *error = "missing or empty RKNN asset: " + path.string();
      }
      return false;
    }
  }
  return true;
}

bool ValidateFiles(
  const std::filesystem::path & directory,
  const std::array<const char *, 5> & names,
  std::string * error)
{
  for (const char * name : names) {
    const auto path = directory / name;
    if (!IsNonEmptyFile(path)) {
      if (error != nullptr) {
        *error = "missing or empty Policy asset: " + path.string();
      }
      return false;
    }
  }
  return true;
}

}  // namespace

bool ValidateRknnAssets(const RknnEngineConfig & config, std::string * error)
{
  if (error != nullptr) {
    error->clear();
  }
  if (config.model_dir.empty() || config.policy_dir.empty()) {
    if (error != nullptr) {
      *error = "RKNN model_dir and policy_dir must both be configured";
    }
    return false;
  }
  if (config.dino_core_mask == 0 || config.siglip_core_mask == 0 ||
    config.policy_core_mask == 0)
  {
    if (error != nullptr) {
      *error = "RKNN core masks must be non-zero";
    }
    return false;
  }

  static constexpr std::array<const char *, 10> kModelFiles{{
      "dinov3_w8a16.rknn",
      "dinov3_w8a16.weight",
      "siglip_w8a16.rknn",
      "siglip_w8a16.weight",
      "policy_adapter_fp.rknn",
      "policy_adapter_fp.weight",
      "policy_backbone_w8a16.rknn",
      "policy_backbone_w8a16.weight",
      "policy_head_fp.rknn",
      "policy_head_fp.weight",
    }};
  static constexpr std::array<const char *, 5> kPolicyFiles{{
      "tokenizer.json",
      "token_embedding.f16.bin",
      "history_markers.f32.bin",
      "current_marker.f32.bin",
      "control_query.f32.bin",
    }};
  return ValidateFiles(config.model_dir, kModelFiles, error) &&
         ValidateFiles(config.policy_dir, kPolicyFiles, error);
}

}  // namespace robottrack_runtime
