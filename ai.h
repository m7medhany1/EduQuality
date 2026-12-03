// Thin client for the Anthropic Messages API (configurable by environment variables).
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "ai_logic.h"

namespace ai {

// AI_API_KEY   : API key (never commit it). Empty => AI features are disabled.
// AI_MODEL     : model id, default "claude-sonnet-5-5".
// AI_BASE_URL  : default "https://api.anthropic.com" (tests point it at a local mock).
// AI_AUTOGRADE : "off" => AI only suggests essay scores, a teacher always decides.
bool enabled();
bool autoGradeEnabled();

// Calls the model. done(ok, text) runs on the main event loop; ok=false on any failure.
void complete(const std::string &system, const std::vector<eq::ChatMsg> &messages, int maxTokens,
              std::function<void(bool, std::string)> done);

}  // namespace ai
