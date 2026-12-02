// Helpers shared by route files (courses.cc, reviews.cc).
#pragma once
#include <drogon/drogon.h>
#include <json/json.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "pages.h"
#include "security.h"
#include "web.h"

namespace ru {

using ErrFn = std::function<void(const orm::DrogonDbException &)>;

inline ErrFn onErr(const CbP &cb, const std::string &url) {
    return [cb, url](const orm::DrogonDbException &e) {
        LOG_ERROR << "db error: " << e.base().what();
        (*cb)(redirect(url));
    };
}

enum Who { kStudent = 1, kTeacher = 2, kAdmin = 4 };

inline int roleBit(const std::string &r) {
    if (r == "student") return kStudent;
    if (r == "teacher") return kTeacher;
    if (r == "admin") return kAdmin;
    return 0;
}

// Sends a redirect/403 and returns false when the user may not proceed.
inline bool guard(const HttpRequestPtr &req, Cb &cb, Auth &u, int mask) {
    u = currentUser(req);
    if (!u.ok) { cb(redirect("/login")); return false; }
    if (!(roleBit(u.role) & mask)) { cb(forbidden(req, detectLang(req), u)); return false; }
    return true;
}

inline bool guardPost(const HttpRequestPtr &req, Cb &cb, Auth &u, int mask, const std::string &fallback) {
    if (!guard(req, cb, u, mask)) return false;
    if (!csrfOk(req)) { cb(redirect(fallback)); return false; }
    return true;
}

inline bool isManagerOf(const Auth &u, int64_t teacherId) {
    return u.role == "admin" || (u.role == "teacher" && u.id == teacherId);
}

inline std::string boolStr(bool b) { return b ? "true" : "false"; }

inline std::vector<std::string> parseOptions(const std::string &json) {
    std::vector<std::string> out;
    if (json.empty()) return out;
    Json::CharReaderBuilder b;
    Json::Value v;
    std::string errs;
    std::unique_ptr<Json::CharReader> rd(b.newCharReader());
    if (!rd->parse(json.data(), json.data() + json.size(), &v, &errs) || !v.isArray()) return out;
    for (const auto &x : v)
        if (x.isString()) out.push_back(x.asString());
    return out;
}

inline std::string optionsToJson(const std::vector<std::string> &opts) {
    Json::Value arr(Json::arrayValue);
    for (const auto &o : opts) arr.append(o);
    Json::StreamWriterBuilder w;
    w["indentation"] = "";
    return Json::writeString(w, arr);
}

inline std::string textOrEmpty(const orm::Field &f) { return f.isNull() ? "" : f.as<std::string>(); }

inline eq::QuestionRow toQuestion(const orm::Row &row, bool withCorrect) {
    eq::QuestionRow q;
    q.id = row["id"].as<int64_t>();
    q.type = row["type"].as<std::string>();
    q.body = row["body"].as<std::string>();
    q.options = parseOptions(textOrEmpty(row["options"]));
    q.maxScore = row["max_score"].as<double>();
    if (withCorrect) {
        q.correct = textOrEmpty(row["correct_answer"]);
        q.rubric = textOrEmpty(row["rubric"]);
    }
    return q;
}

inline std::vector<std::string> splitLines(const std::string &s) {
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= s.size()) {
        size_t p = s.find('\n', start);
        std::string line = eq::trim(s.substr(start, p == std::string::npos ? std::string::npos : p - start));
        if (!line.empty()) out.push_back(line);
        if (p == std::string::npos) break;
        start = p + 1;
    }
    return out;
}

inline bool parseDouble(const std::string &s, double &out) {
    if (s.empty() || s.size() > 12) return false;
    try {
        size_t used = 0;
        out = std::stod(s, &used);
        return used == s.size() && std::isfinite(out);
    } catch (...) {
        return false;
    }
}

}  // namespace ru
