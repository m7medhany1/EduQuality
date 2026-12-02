// Automatic grading rules. No Drogon / OpenSSL dependency (unit-testable).
#pragma once
#include <cctype>
#include <string>
#include <vector>

namespace eq {

struct GradeResult {
    bool hasScore = false;   // false => no score yet (essay)
    double score = 0;
    bool hasConf = false;
    double conf = 0;
    std::string status = "final";  // final | needs_review
};

// Normalises text for comparison: lowercase ASCII, collapse spaces, and for Arabic:
// remove diacritics and tatweel, unify alef forms, ta marbuta/heh, alef maqsura/ya, Arabic-Indic digits.
inline std::string normText(const std::string &in) {
    std::string out;
    bool lastSpace = true;
    for (size_t i = 0; i < in.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(in[i]);
        if (c == 0xD9 && i + 1 < in.size()) {
            unsigned char d = static_cast<unsigned char>(in[i + 1]);
            if ((d >= 0x8B && d <= 0x92) || d == 0x80) { ++i; continue; }
            if (d >= 0xA0 && d <= 0xA9) { out.push_back(static_cast<char>('0' + (d - 0xA0))); lastSpace = false; ++i; continue; }
            if (d == 0x89) { out += "\xD9\x8A"; lastSpace = false; ++i; continue; }
        }
        if (c == 0xD8 && i + 1 < in.size()) {
            unsigned char d = static_cast<unsigned char>(in[i + 1]);
            if (d == 0xA3 || d == 0xA5 || d == 0xA2) { out += "\xD8\xA7"; lastSpace = false; ++i; continue; }
            if (d == 0xA9) { out += "\xD9\x87"; lastSpace = false; ++i; continue; }
        }
        if (c < 128 && std::isspace(c)) {
            if (!lastSpace) { out.push_back(' '); lastSpace = true; }
            continue;
        }
        out.push_back(c < 128 ? static_cast<char>(std::tolower(c)) : static_cast<char>(c));
        lastSpace = false;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

inline std::vector<std::string> splitAccepted(const std::string &correct) {
    std::vector<std::string> v;
    size_t start = 0;
    while (true) {
        size_t p = correct.find('|', start);
        std::string part = normText(correct.substr(start, p == std::string::npos ? std::string::npos : p - start));
        if (!part.empty()) v.push_back(part);
        if (p == std::string::npos) break;
        start = p + 1;
    }
    return v;
}

// type: mcq | true_false | short | essay
inline GradeResult gradeAnswer(const std::string &type, const std::string &answer,
                               const std::string &correct, double maxScore) {
    GradeResult g;
    const std::string a = normText(answer);
    if (a.empty()) {  // unanswered
        g.hasScore = true; g.score = 0; g.hasConf = true; g.conf = 1; g.status = "final";
        return g;
    }
    if (type == "mcq" || type == "true_false") {
        g.hasScore = true;
        g.score = (a == normText(correct)) ? maxScore : 0;
        g.hasConf = true; g.conf = 1; g.status = "final";
        return g;
    }
    if (type == "short") {
        bool match = false;
        for (const auto &acc : splitAccepted(correct))
            if (acc == a) { match = true; break; }
        g.hasScore = true;
        g.score = match ? maxScore : 0;
        g.hasConf = true;
        g.conf = match ? 1.0 : 0.6;
        g.status = match ? "final" : "needs_review";  // a wrong-looking short answer goes to a teacher
        return g;
    }
    // essay: no automatic score in Phase 3 (AI suggestion comes in Phase 5)
    g.hasScore = false;
    g.hasConf = false;
    g.status = "needs_review";
    return g;
}

}  // namespace eq
