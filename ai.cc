#include "ai.h"

#include <drogon/drogon.h>
#include <json/json.h>

#include <cstdlib>
#include <memory>

namespace ai {
namespace {

struct Config {
    std::string key, model, baseUrl;
    bool autoGrade = true;
};

std::string getenvOr(const char *k, const char *d) {
    const char *v = std::getenv(k);
    return (v && *v) ? v : d;
}

const Config &cfg() {
    static const Config c = [] {
        Config x;
        x.key = getenvOr("AI_API_KEY", "");
        x.model = getenvOr("AI_MODEL", "claude-sonnet-5-5");
        x.baseUrl = getenvOr("AI_BASE_URL", "https://api.anthropic.com");
        x.autoGrade = (getenvOr("AI_AUTOGRADE", "on") != "off");
        return x;
    }();
    return c;
}

}  // namespace

bool enabled() { return !cfg().key.empty(); }
bool autoGradeEnabled() { return cfg().autoGrade; }

void complete(const std::string &system, const std::vector<eq::ChatMsg> &messages, int maxTokens,
              std::function<void(bool, std::string)> done) {
    if (!enabled() || messages.empty()) { done(false, ""); return; }

    Json::Value body;
    body["model"] = cfg().model;
    body["max_tokens"] = maxTokens;
    body["system"] = system;
    Json::Value arr(Json::arrayValue);
    for (const auto &m : messages) {
        Json::Value j;
        j["role"] = m.role;
        j["content"] = m.content;
        arr.append(j);
    }
    body["messages"] = arr;

    auto client = drogon::HttpClient::newHttpClient(cfg().baseUrl, drogon::app().getLoop());
    auto req = drogon::HttpRequest::newHttpJsonRequest(body);
    req->setMethod(drogon::Post);
    req->setPath("/v1/messages");
    req->addHeader("x-api-key", cfg().key);
    req->addHeader("anthropic-version", "2023-06-01");

    // `client` is captured so the connection object lives until the callback has run.
    client->sendRequest(
        req,
        [client, done](drogon::ReqResult result, const drogon::HttpResponsePtr &resp) {
            if (result != drogon::ReqResult::Ok || !resp) {
                LOG_ERROR << "AI request failed (network/timeout), code " << static_cast<int>(result);
                done(false, "");
                return;
            }
            std::string payload(resp->body());
            if (resp->statusCode() != drogon::k200OK) {
                LOG_ERROR << "AI request returned HTTP " << static_cast<int>(resp->statusCode()) << ": " << payload.substr(0, 300);
                done(false, "");
                return;
            }
            Json::CharReaderBuilder b;
            Json::Value v;
            std::string errs;
            std::unique_ptr<Json::CharReader> rd(b.newCharReader());
            if (!rd->parse(payload.data(), payload.data() + payload.size(), &v, &errs) || !v["content"].isArray()) {
                LOG_ERROR << "AI reply could not be parsed";
                done(false, "");
                return;
            }
            std::string text;
            for (const auto &blk : v["content"])
                if (blk["type"].asString() == "text") text += blk["text"].asString();
            done(!text.empty(), text);
        },
        60.0);
}

}  // namespace ai
