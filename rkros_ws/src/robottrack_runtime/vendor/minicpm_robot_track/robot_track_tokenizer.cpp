// Copyright (c) 2026 by Rockchip Electronics Co., Ltd. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

#include "robot_track_tokenizer.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "tokenizers_cpp.h"

namespace minicpm_robot_track
{
namespace
{

std::string ReadTextFile(const std::string & path)
{
  std::ifstream stream(path, std::ios::binary);
  if (!stream) {
    throw std::runtime_error("failed to open tokenizer file: " + path);
  }
  return std::string(
    std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

}  // namespace

class RobotTrackTokenizer::Impl
{
public:
  explicit Impl(const std::string & tokenizer_json_path)
  : tokenizer(tokenizers::Tokenizer::FromBlobJSON(ReadTextFile(tokenizer_json_path)))
  {
    if (!tokenizer) {
      throw std::runtime_error("failed to load tokenizer JSON");
    }
  }

  std::unique_ptr<tokenizers::Tokenizer> tokenizer;
};

RobotTrackTokenizer::RobotTrackTokenizer(const std::string & tokenizer_json_path)
: impl_(std::make_unique<Impl>(tokenizer_json_path)) {}

RobotTrackTokenizer::~RobotTrackTokenizer() = default;

std::vector<std::int64_t> RobotTrackTokenizer::Encode(
  const std::string & text, std::size_t max_tokens) const
{
  constexpr std::int64_t kBosTokenId = 1;
  if (max_tokens == 0) {
    throw std::runtime_error("max_tokens must be positive");
  }
  const std::vector<std::int32_t> encoded = impl_->tokenizer->Encode(text);
  std::vector<std::int64_t> result;
  result.reserve(std::min(max_tokens, encoded.size() + 1));
  if (encoded.empty() || encoded.front() != kBosTokenId) {
    result.push_back(kBosTokenId);
  }
  for (std::int32_t token : encoded) {
    if (result.size() == max_tokens) {
      break;
    }
    result.push_back(token);
  }
  return result;
}

}  // namespace minicpm_robot_track
