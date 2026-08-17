#include "robottrack_runtime/rknn_assets.hpp"

#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace
{

class TempAssets
{
public:
  TempAssets()
  {
    root = std::filesystem::temp_directory_path() / "robottrack_runtime_assets_test";
    std::filesystem::remove_all(root);
    model = root / "model";
    policy = root / "policy";
    std::filesystem::create_directories(model);
    std::filesystem::create_directories(policy);
  }

  ~TempAssets() {std::filesystem::remove_all(root);}

  void Populate()
  {
    static constexpr std::array<const char *, 10> models{{
        "dinov3_w8a16.rknn", "dinov3_w8a16.weight",
        "siglip_w8a16.rknn", "siglip_w8a16.weight",
        "policy_adapter_fp.rknn", "policy_adapter_fp.weight",
        "policy_backbone_w8a16.rknn", "policy_backbone_w8a16.weight",
        "policy_head_fp.rknn", "policy_head_fp.weight",
      }};
    static constexpr std::array<const char *, 5> policies{{
        "tokenizer.json", "token_embedding.f16.bin", "history_markers.f32.bin",
        "current_marker.f32.bin", "control_query.f32.bin",
      }};
    for (const char * name : models) {
      std::ofstream(model / name, std::ios::binary).put('x');
    }
    for (const char * name : policies) {
      std::ofstream(policy / name, std::ios::binary).put('x');
    }
  }

  std::filesystem::path root;
  std::filesystem::path model;
  std::filesystem::path policy;
};

bool Expect(bool condition, const char * message)
{
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
  }
  return condition;
}

}  // namespace

int main()
{
  TempAssets assets;
  robottrack_runtime::RknnEngineConfig config;
  config.model_dir = assets.model.string();
  config.policy_dir = assets.policy.string();
  std::string error;

  bool ok = true;
  ok &= Expect(!robottrack_runtime::ValidateRknnAssets(config, &error),
    "empty asset directories must fail");
  ok &= Expect(error.find("dinov3_w8a16.rknn") != std::string::npos,
    "missing model path must be reported");

  assets.Populate();
  ok &= Expect(robottrack_runtime::ValidateRknnAssets(config, &error),
    "complete non-empty assets must pass");
  ok &= Expect(error.empty(), "successful validation must clear the error");

  std::ofstream(assets.policy / "tokenizer.json", std::ios::binary | std::ios::trunc);
  ok &= Expect(!robottrack_runtime::ValidateRknnAssets(config, &error),
    "empty policy asset must fail");
  ok &= Expect(error.find("tokenizer.json") != std::string::npos,
    "empty policy path must be reported");

  config.policy_core_mask = 0;
  ok &= Expect(!robottrack_runtime::ValidateRknnAssets(config, &error),
    "zero core mask must fail");

  if (ok) {
    std::cout << "4 RKNN asset tests passed\n";
  }
  return ok ? 0 : 1;
}
