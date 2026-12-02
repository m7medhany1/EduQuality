// EduQuality - Phase 3: courses, assessments, questions, exam taking, automatic grading.
// All SQL parameters are passed as strings and cast in SQL, to avoid driver type-matching issues.
#include <drogon/drogon.h>
#include <json/json.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "grading.h"
#include "pages.h"
#include "routes.h"
#include "security.h"
#include "web.h"

namespace {

using ErrFn = std::function<void(const orm::DrogonDbException &)>;

ErrFn onErr(const CbP &cb, const std::string &url) {
    return [cb, url](const orm::DrogonDbException &e) {
        LOG_ERROR << "db error: " << e.base().what();
        (*cb)(redirect(url));
    };
}

enum Who { kStudent = 1, kTeacher = 2, kAdmin = 4 };

int roleBit(const std::string &r) {
    if (r == "student") return kStudent;
    if (r == "teacher") return kTeacher;
    if (r == "admin") return kAdmin;
    return 0;
}

// Sends a redirect/403 and returns false when the user may not proceed.
bool guard(const HttpRequestPtr &req, Cb &cb, Auth &u, int mask) {
    u = currentUser(req);
    if (!u.ok) { cb(redirect("/login")); return false; }
    if (!(roleBit(u.role) & mask)) { cb(forbidden(req, detectLang(req), u)); return false; }
    return true;
}

bool guardPost(const HttpRequestPtr &req, Cb &cb, Auth &u, int mask, const std::string &fallback) {
    if (!guard(req, cb, u, mask)) return false;
    if (!csrfOk(req)) { cb(redirect(fallback)); return false; }
    return true;
}

bool isManagerOf(const Auth &u, int64_t teacherId) {
    return u.role == "admin" || (u.role == "teacher" && u.id == teacherId);
}

std::string boolStr(bool b) { return b ? "true" : "false"; }

std::vector<std::string> parseOptions(const std::string &json) {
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

std::string optionsToJson(const std::vector<std::string> &opts) {
    Json::Value arr(Json::arrayValue);
    for (const auto &o : opts) arr.append(o);
    Json::StreamWriterBuilder w;
    w["indentation"] = "";
    return Json::writeString(w, arr);
}

std::string textOrEmpty(const orm::Field &f) { return f.isNull() ? "" : f.as<std::string>(); }

eq::QuestionRow toQuestion(const orm::Row &row, bool withCorrect) {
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

std::vector<std::string> splitLines(const std::string &s) {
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

bool parseDouble(const std::string &s, double &out) {
    if (s.empty() || s.size() > 12) return false;
    try {
        size_t used = 0;
        out = std::stod(s, &used);
        return used == s.size() && std::isfinite(out);
    } catch (...) {
        return false;
    }
}

const char *kQuestionsForTeacher =
    "SELECT id, type::text AS type, body, options::text AS options, correct_answer, rubric, "
    "max_score::float8 AS max_score FROM questions WHERE assessment_id = $1::bigint ORDER BY position, id";

const char *kQuestionsForStudent =
    "SELECT id, type::text AS type, body, options::text AS options, max_score::float8 AS max_score "
    "FROM questions WHERE assessment_id = $1::bigint ORDER BY position, id";

}  // namespace

void registerCourseRoutes() {
    // ---------------- GET /courses ----------------
    app().registerHandler(
        "/courses",
        [](const HttpRequestPtr &req, Cb &&cb) {
            Auth u;
            if (!guard(req, cb, u, kStudent | kTeacher | kAdmin)) return;
            auto lang = detectLang(req);
            auto ctx = makeCtx(req, lang, u);
            std::string msg = req->getParameter("msg");
            bool isStudent = (u.role == "student");
            bool canCreate = !isStudent;
            std::string uid = std::to_string(u.id);
            std::string all = boolStr(isStudent || u.role == "admin");
            auto shared = std::make_shared<Cb>(std::move(cb));
            app().getDbClient()->execSqlAsync(
                "SELECT c.id, c.code, c.title_ar, c.title_en, u.full_name AS teacher, "
                "EXISTS (SELECT 1 FROM enrollments e WHERE e.course_id = c.id AND e.student_id = $1::bigint) AS enrolled "
                "FROM courses c JOIN users u ON u.id = c.teacher_id "
                "WHERE ($2::boolean OR c.teacher_id = $1::bigint) ORDER BY c.id DESC",
                [shared, ctx, lang, msg, isStudent, canCreate](const orm::Result &r) {
                    std::vector<eq::CourseRow> rows;
                    for (const auto &row : r) {
                        eq::CourseRow x;
                        x.id = row["id"].as<int64_t>();
                        x.code = row["code"].as<std::string>();
                        x.titleAr = row["title_ar"].as<std::string>();
                        x.titleEn = row["title_en"].as<std::string>();
                        x.teacher = row["teacher"].as<std::string>();
                        x.enrolled = row["enrolled"].as<bool>();
                        rows.push_back(std::move(x));
                    }
                    (*shared)(htmlResp(lang, eq::coursesPage(ctx, isStudent, canCreate, rows, msg)));
                },
                onErr(shared, "/dashboard"), uid, all);
        },
        {Get});

    // ---------------- POST /courses/new ----------------
    app().registerHandler(
        "/courses/new",
        [](const HttpRequestPtr &req, Cb &&cb) {
            Auth u;
            if (!guardPost(req, cb, u, kTeacher | kAdmin, "/courses?msg=invalid")) return;
            std::string code = eq::trim(req->getParameter("code"));
            std::transform(code.begin(), code.end(), code.begin(), [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
            std::string titleAr = eq::trim(req->getParameter("title_ar"));
            std::string titleEn = eq::trim(req->getParameter("title_en"));
            std::string desc = eq::trim(req->getParameter("description"));
            bool codeOk = code.size() >= 2 && code.size() <= 20 &&
                          std::all_of(code.begin(), code.end(), [](unsigned char ch) { return std::isalnum(ch) || ch == '-'; });
            if (!codeOk || titleAr.empty() || titleAr.size() > 120 || titleEn.empty() || titleEn.size() > 120 || desc.size() > 1000) {
                cb(redirect("/courses?msg=invalid"));
                return;
            }
            std::string uid = std::to_string(u.id);
            auto shared = std::make_shared<Cb>(std::move(cb));
            app().getDbClient()->execSqlAsync(
                "INSERT INTO courses (code, title_ar, title_en, description, teacher_id) "
                "VALUES ($1::text, $2::text, $3::text, NULLIF($4::text, ''), $5::bigint) "
                "ON CONFLICT (code) DO NOTHING RETURNING id",
                [shared](const orm::Result &r) {
                    if (r.empty()) { (*shared)(redirect("/courses?msg=exists")); return; }
                    (*shared)(redirect("/course?id=" + std::to_string(r[0]["id"].as<int64_t>()) + "&msg=created"));
                },
                onErr(shared, "/courses?msg=invalid"), code, titleAr, titleEn, desc, uid);
        },
        {Post});

    // ---------------- POST /courses/enroll ----------------
    app().registerHandler(
        "/courses/enroll",
        [](const HttpRequestPtr &req, Cb &&cb) {
            Auth u;
            if (!guardPost(req, cb, u, kStudent, "/courses?msg=invalid")) return;
            long long cid = 0;
            if (!eq::parseId(req->getParameter("course_id"), cid)) { cb(redirect("/courses?msg=invalid")); return; }
            std::string cids = std::to_string(cid), uid = std::to_string(u.id);
            auto shared = std::make_shared<Cb>(std::move(cb));
            app().getDbClient()->execSqlAsync(
                "INSERT INTO enrollments (course_id, student_id) "
                "SELECT c.id, $2::bigint FROM courses c WHERE c.id = $1::bigint "
                "ON CONFLICT DO NOTHING RETURNING course_id",
                [shared, cids](const orm::Result &r) {
                    (*shared)(redirect("/course?id=" + cids + (r.empty() ? "" : "&msg=enrolled")));
                },
                onErr(shared, "/courses?msg=invalid"), cids, uid);
        },
        {Post});

    // ---------------- GET /course?id= ----------------
    app().registerHandler(
        "/course",
        [](const HttpRequestPtr &req, Cb &&cb) {
            Auth u;
            if (!guard(req, cb, u, kStudent | kTeacher | kAdmin)) return;
            long long cid = 0;
            if (!eq::parseId(req->getParameter("id"), cid)) { cb(redirect("/courses")); return; }
            auto lang = detectLang(req);
            auto ctx = makeCtx(req, lang, u);
            std::string msg = req->getParameter("msg");
            std::string cids = std::to_string(cid), uid = std::to_string(u.id);
            auto shared = std::make_shared<Cb>(std::move(cb));
            auto fwdReq = req;
            app().getDbClient()->execSqlAsync(
                "SELECT c.id, c.code, c.title_ar, c.title_en, c.description, c.teacher_id, u.full_name AS teacher, "
                "EXISTS (SELECT 1 FROM enrollments e WHERE e.course_id = c.id AND e.student_id = $2::bigint) AS enrolled "
                "FROM courses c JOIN users u ON u.id = c.teacher_id WHERE c.id = $1::bigint",
                [shared, ctx, lang, msg, u, cids, uid, fwdReq](const orm::Result &r) {
                    if (r.empty()) { (*shared)(redirect("/courses")); return; }
                    eq::CourseRow course;
                    course.id = r[0]["id"].as<int64_t>();
                    course.code = r[0]["code"].as<std::string>();
                    course.titleAr = r[0]["title_ar"].as<std::string>();
                    course.titleEn = r[0]["title_en"].as<std::string>();
                    course.description = textOrEmpty(r[0]["description"]);
                    course.teacher = r[0]["teacher"].as<std::string>();
                    bool enrolled = r[0]["enrolled"].as<bool>();
                    bool manager = isManagerOf(u, r[0]["teacher_id"].as<int64_t>());
                    bool isStudent = (u.role == "student");
                    if (!manager && !isStudent) { (*shared)(forbidden(fwdReq, lang, u)); return; }
                    if (isStudent && !enrolled) {
                        (*shared)(htmlResp(lang, eq::coursePage(ctx, course, {}, false, true, false, msg)));
                        return;
                    }
                    app().getDbClient()->execSqlAsync(
                        "SELECT a.id, a.title, COALESCE(a.duration_minutes, 0) AS duration, a.published, "
                        "(SELECT COUNT(*) FROM questions q WHERE q.assessment_id = a.id) AS nq, "
                        "EXISTS (SELECT 1 FROM submissions s WHERE s.assessment_id = a.id AND s.student_id = $2::bigint) AS submitted "
                        "FROM assessments a WHERE a.course_id = $1::bigint AND ($3::boolean OR a.published) ORDER BY a.id",
                        [shared, ctx, lang, msg, course, manager, isStudent, enrolled](const orm::Result &ar) {
                            std::vector<eq::AssessRow> as;
                            for (const auto &row : ar) {
                                eq::AssessRow a;
                                a.id = row["id"].as<int64_t>();
                                a.title = row["title"].as<std::string>();
                                a.duration = row["duration"].as<int>();
                                a.published = row["published"].as<bool>();
                                a.nq = row["nq"].as<int64_t>();
                                a.submitted = row["submitted"].as<bool>();
                                as.push_back(std::move(a));
                            }
                            (*shared)(htmlResp(lang, eq::coursePage(ctx, course, as, manager, isStudent, enrolled, msg)));
                        },
                        onErr(shared, "/courses"), std::to_string(course.id), std::string(uid), boolStr(manager));
                },
                onErr(shared, "/courses"), cids, uid);
        },
        {Get});

    // ---------------- POST /assessments/new ----------------
    app().registerHandler(
        "/assessments/new",
        [](const HttpRequestPtr &req, Cb &&cb) {
            Auth u;
            if (!guardPost(req, cb, u, kTeacher | kAdmin, "/courses?msg=invalid")) return;
            long long cid = 0;
            if (!eq::parseId(req->getParameter("course_id"), cid)) { cb(redirect("/courses?msg=invalid")); return; }
            std::string back = "/course?id=" + std::to_string(cid) + "&msg=invalid";
            std::string title = eq::trim(req->getParameter("title"));
            if (title.empty() || title.size() > 200) { cb(redirect(back)); return; }
            std::string duration;
            std::string dur = eq::trim(req->getParameter("duration"));
            if (!dur.empty()) {
                long long d = 0;
                if (!eq::parseId(dur, d) || d < 1 || d > 600) { cb(redirect(back)); return; }
                duration = std::to_string(d);
            }
            double thr = 0.75;
            std::string thrIn = eq::trim(req->getParameter("threshold"));
            if (!thrIn.empty() && (!parseDouble(thrIn, thr) || thr < 0.5 || thr > 1.0)) { cb(redirect(back)); return; }
            char tbuf[16];
            std::snprintf(tbuf, sizeof tbuf, "%.2f", thr);
            std::string thrStr = tbuf, cids = std::to_string(cid), uid = std::to_string(u.id), admin = boolStr(u.role == "admin");
            auto shared = std::make_shared<Cb>(std::move(cb));
            app().getDbClient()->execSqlAsync(
                "INSERT INTO assessments (course_id, title, duration_minutes, review_threshold, created_by) "
                "SELECT c.id, $2::text, NULLIF($3::text, '')::int, $4::numeric, $5::bigint FROM courses c "
                "WHERE c.id = $1::bigint AND ($6::boolean OR c.teacher_id = $5::bigint) RETURNING id",
                [shared](const orm::Result &r) {
                    if (r.empty()) { (*shared)(redirect("/courses?msg=invalid")); return; }
                    (*shared)(redirect("/assessment/manage?id=" + std::to_string(r[0]["id"].as<int64_t>()) + "&msg=created"));
                },
                onErr(shared, back), cids, title, duration, thrStr, uid, admin);
        },
        {Post});

    // ---------------- GET /assessment/manage?id= ----------------
    app().registerHandler(
        "/assessment/manage",
        [](const HttpRequestPtr &req, Cb &&cb) {
            Auth u;
            if (!guard(req, cb, u, kTeacher | kAdmin)) return;
            long long aid = 0;
            if (!eq::parseId(req->getParameter("id"), aid)) { cb(redirect("/courses")); return; }
            auto lang = detectLang(req);
            auto ctx = makeCtx(req, lang, u);
            std::string msg = req->getParameter("msg"), aids = std::to_string(aid);
            auto shared = std::make_shared<Cb>(std::move(cb));
            auto fwdReq = req;
            app().getDbClient()->execSqlAsync(
                "SELECT a.title, a.published, a.course_id, COALESCE(a.duration_minutes, 0) AS duration, "
                "a.review_threshold::float8 AS thr, c.teacher_id, "
                "(SELECT COUNT(*) FROM submissions s WHERE s.assessment_id = a.id) AS nsub "
                "FROM assessments a JOIN courses c ON c.id = a.course_id WHERE a.id = $1::bigint",
                [shared, ctx, lang, msg, u, aid, aids, fwdReq](const orm::Result &r) {
                    if (r.empty()) { (*shared)(redirect("/courses")); return; }
                    if (!isManagerOf(u, r[0]["teacher_id"].as<int64_t>())) { (*shared)(forbidden(fwdReq, lang, u)); return; }
                    std::string title = r[0]["title"].as<std::string>();
                    bool published = r[0]["published"].as<bool>();
                    long long courseId = r[0]["course_id"].as<int64_t>();
                    int duration = r[0]["duration"].as<int>();
                    double thr = r[0]["thr"].as<double>();
                    long long nsub = r[0]["nsub"].as<int64_t>();
                    app().getDbClient()->execSqlAsync(
                        kQuestionsForTeacher,
                        [shared, ctx, lang, msg, aid, title, published, courseId, duration, thr, nsub](const orm::Result &qr) {
                            std::vector<eq::QuestionRow> qs;
                            for (const auto &row : qr) qs.push_back(toQuestion(row, true));
                            (*shared)(htmlResp(lang, eq::managePage(ctx, aid, title, courseId, published, duration, thr, nsub, qs, msg)));
                        },
                        onErr(shared, "/courses"), std::string(aids));
                },
                onErr(shared, "/courses"), std::string(aids));
        },
        {Get});

    // ---------------- POST /questions/new ----------------
    app().registerHandler(
        "/questions/new",
        [](const HttpRequestPtr &req, Cb &&cb) {
            Auth u;
            if (!guardPost(req, cb, u, kTeacher | kAdmin, "/courses?msg=invalid")) return;
            long long aid = 0;
            if (!eq::parseId(req->getParameter("assessment_id"), aid)) { cb(redirect("/courses?msg=invalid")); return; }
            std::string aids = std::to_string(aid);
            std::string back = "/assessment/manage?id=" + aids + "&msg=invalid";
            std::string type = req->getParameter("type");
            std::string body = eq::trim(req->getParameter("body"));
            std::string correct = eq::trim(req->getParameter("correct"));
            std::string rubric = eq::trim(req->getParameter("rubric"));
            double maxScore = 1;
            if (!parseDouble(eq::trim(req->getParameter("max_score")), maxScore) || maxScore < 0.5 || maxScore > 100) { cb(redirect(back)); return; }
            if (body.empty() || body.size() > 2000 || correct.size() > 500 || rubric.size() > 1000) { cb(redirect(back)); return; }
            std::string optionsJson;  // empty => NULL
            if (type == "mcq") {
                auto opts = splitLines(req->getParameter("options"));
                long long idx = 0;
                if (opts.size() < 2 || opts.size() > 8 || !eq::parseId(correct, idx) || idx < 1 || idx > static_cast<long long>(opts.size())) {
                    cb(redirect(back));
                    return;
                }
                for (const auto &o : opts)
                    if (o.size() > 200) { cb(redirect(back)); return; }
                optionsJson = optionsToJson(opts);
                correct = std::to_string(idx - 1);  // stored as 0-based index
            } else if (type == "true_false") {
                std::string c = eq::normEmail(correct);  // trim + lowercase
                if (c != "true" && c != "false") { cb(redirect(back)); return; }
                correct = c;
            } else if (type == "short") {
                if (correct.empty()) { cb(redirect(back)); return; }
            } else if (type != "essay") {
                cb(redirect(back));
                return;
            }
            char mbuf[16];
            std::snprintf(mbuf, sizeof mbuf, "%.2f", maxScore);
            std::string maxStr = mbuf, uid = std::to_string(u.id), admin = boolStr(u.role == "admin");
            auto shared = std::make_shared<Cb>(std::move(cb));
            app().getDbClient()->execSqlAsync(
                "INSERT INTO questions (assessment_id, type, body, options, correct_answer, rubric, max_score, position) "
                "SELECT a.id, $2::question_type, $3::text, NULLIF($4::text, '')::jsonb, NULLIF($5::text, ''), NULLIF($6::text, ''), $7::numeric, "
                "COALESCE((SELECT MAX(q.position) FROM questions q WHERE q.assessment_id = a.id), 0) + 1 "
                "FROM assessments a JOIN courses c ON c.id = a.course_id "
                "WHERE a.id = $1::bigint AND NOT a.published AND ($8::boolean OR c.teacher_id = $9::bigint) RETURNING id",
                [shared, aids](const orm::Result &r) {
                    (*shared)(redirect("/assessment/manage?id=" + aids + (r.empty() ? "&msg=locked" : "&msg=saved")));
                },
                onErr(shared, back), aids, type, body, optionsJson, correct, rubric, maxStr, admin, uid);
        },
        {Post});

    // ---------------- POST /assessments/publish ----------------
    app().registerHandler(
        "/assessments/publish",
        [](const HttpRequestPtr &req, Cb &&cb) {
            Auth u;
            if (!guardPost(req, cb, u, kTeacher | kAdmin, "/courses?msg=invalid")) return;
            long long aid = 0;
            if (!eq::parseId(req->getParameter("id"), aid)) { cb(redirect("/courses?msg=invalid")); return; }
            std::string aids = std::to_string(aid);
            bool publish = (req->getParameter("publish") == "true");
            std::string pub = boolStr(publish), admin = boolStr(u.role == "admin"), uid = std::to_string(u.id);
            auto shared = std::make_shared<Cb>(std::move(cb));
            app().getDbClient()->execSqlAsync(
                "UPDATE assessments a SET published = $2::boolean FROM courses c "
                "WHERE a.id = $1::bigint AND c.id = a.course_id AND ($3::boolean OR c.teacher_id = $4::bigint) "
                "AND (($2::boolean AND EXISTS (SELECT 1 FROM questions q WHERE q.assessment_id = a.id)) "
                "  OR (NOT $2::boolean AND NOT EXISTS (SELECT 1 FROM submissions s WHERE s.assessment_id = a.id))) "
                "RETURNING a.id",
                [shared, aids, publish](const orm::Result &r) {
                    std::string m = r.empty() ? (publish ? "need_question" : "locked") : (publish ? "published" : "unpublished");
                    (*shared)(redirect("/assessment/manage?id=" + aids + "&msg=" + m));
                },
                onErr(shared, "/assessment/manage?id=" + aids + "&msg=invalid"), aids, pub, admin, uid);
        },
        {Post});

    // ---------------- GET /assessment?id=  (student takes the exam) ----------------
    app().registerHandler(
        "/assessment",
        [](const HttpRequestPtr &req, Cb &&cb) {
            Auth u;
            if (!guard(req, cb, u, kStudent)) return;
            long long aid = 0;
            if (!eq::parseId(req->getParameter("id"), aid)) { cb(redirect("/courses")); return; }
            auto lang = detectLang(req);
            auto ctx = makeCtx(req, lang, u);
            std::string aids = std::to_string(aid), uid = std::to_string(u.id);
            auto shared = std::make_shared<Cb>(std::move(cb));
            app().getDbClient()->execSqlAsync(
                "SELECT a.title, COALESCE(a.duration_minutes, 0) AS duration, "
                "EXISTS (SELECT 1 FROM submissions s WHERE s.assessment_id = a.id AND s.student_id = $2::bigint) AS submitted "
                "FROM assessments a JOIN enrollments e ON e.course_id = a.course_id AND e.student_id = $2::bigint "
                "WHERE a.id = $1::bigint AND a.published",
                [shared, ctx, lang, aid, aids](const orm::Result &r) {
                    if (r.empty()) { (*shared)(redirect("/courses?msg=enroll_first")); return; }
                    if (r[0]["submitted"].as<bool>()) { (*shared)(redirect("/result?id=" + aids)); return; }
                    std::string title = r[0]["title"].as<std::string>();
                    int duration = r[0]["duration"].as<int>();
                    app().getDbClient()->execSqlAsync(
                        kQuestionsForStudent,
                        [shared, ctx, lang, aid, title, duration](const orm::Result &qr) {
                            std::vector<eq::QuestionRow> qs;
                            for (const auto &row : qr) qs.push_back(toQuestion(row, false));
                            (*shared)(htmlResp(lang, eq::takePage(ctx, aid, title, duration, qs)));
                        },
                        onErr(shared, "/courses"), std::string(aids));
                },
                onErr(shared, "/courses"), aids, uid);
        },
        {Get});

    // ---------------- POST /assessment/submit ----------------
    app().registerHandler(
        "/assessment/submit",
        [](const HttpRequestPtr &req, Cb &&cb) {
            Auth u;
            if (!guardPost(req, cb, u, kStudent, "/courses?msg=invalid")) return;
            long long aid = 0;
            if (!eq::parseId(req->getParameter("id"), aid)) { cb(redirect("/courses")); return; }
            std::string aids = std::to_string(aid), uid = std::to_string(u.id);
            auto shared = std::make_shared<Cb>(std::move(cb));
            auto fwdReq = req;
            app().getDbClient()->execSqlAsync(
                "SELECT id, type::text AS type, correct_answer, max_score::float8 AS max_score "
                "FROM questions WHERE assessment_id = $1::bigint ORDER BY position, id",
                [shared, fwdReq, aids, uid](const orm::Result &qr) {
                    if (qr.empty()) { (*shared)(redirect("/courses")); return; }
                    Json::Value arr(Json::arrayValue);
                    bool anyPending = false;
                    for (const auto &row : qr) {
                        int64_t qid = row["id"].as<int64_t>();
                        std::string type = row["type"].as<std::string>();
                        std::string correct = textOrEmpty(row["correct_answer"]);
                        double maxScore = row["max_score"].as<double>();
                        std::string ans = fwdReq->getParameter("q_" + std::to_string(qid));
                        ans.erase(std::remove(ans.begin(), ans.end(), '\0'), ans.end());
                        if (ans.size() > 20000) ans.resize(20000);
                        auto g = eq::gradeAnswer(type, ans, correct, maxScore);
                        if (g.status == "needs_review") anyPending = true;
                        Json::Value it;
                        it["qid"] = Json::Int64(qid);
                        it["txt"] = ans;
                        it["score"] = g.hasScore ? Json::Value(g.score) : Json::Value();
                        it["conf"] = g.hasConf ? Json::Value(g.conf) : Json::Value();
                        it["status"] = g.status;
                        it["fb"] = Json::Value();
                        arr.append(it);
                    }
                    Json::StreamWriterBuilder w;
                    w["indentation"] = "";
                    std::string js = Json::writeString(w, arr);
                    std::string subStatus = anyPending ? "submitted" : "graded";
                    // One atomic statement: submission + answers + grades (or nothing, if already submitted / not allowed).
                    app().getDbClient()->execSqlAsync(
                        "WITH s AS ("
                        "  INSERT INTO submissions (assessment_id, student_id, status, submitted_at) "
                        "  SELECT a.id, $2::bigint, $3::submission_status, now() "
                        "  FROM assessments a JOIN enrollments e ON e.course_id = a.course_id AND e.student_id = $2::bigint "
                        "  WHERE a.id = $1::bigint AND a.published "
                        "  ON CONFLICT (assessment_id, student_id) DO NOTHING RETURNING id"
                        "), ans AS ("
                        "  INSERT INTO answers (submission_id, question_id, answer_text) "
                        "  SELECT s.id, x.qid, x.txt FROM s, "
                        "  jsonb_to_recordset($4::jsonb) AS x(qid bigint, txt text, score numeric, conf numeric, status text, fb text) "
                        "  RETURNING id, question_id"
                        ") "
                        "INSERT INTO grades (answer_id, auto_score, confidence, ai_feedback, status) "
                        "SELECT ans.id, x.score, x.conf, x.fb, x.status::grade_status FROM ans "
                        "JOIN jsonb_to_recordset($4::jsonb) AS x(qid bigint, txt text, score numeric, conf numeric, status text, fb text) "
                        "ON x.qid = ans.question_id RETURNING id",
                        [shared, aids](const orm::Result &) { (*shared)(redirect("/result?id=" + aids)); },
                        onErr(shared, "/courses?msg=invalid"), std::string(aids), std::string(uid), subStatus, js);
                },
                onErr(shared, "/courses"), std::string(aids));
        },
        {Post});

    // ---------------- GET /result?id= ----------------
    app().registerHandler(
        "/result",
        [](const HttpRequestPtr &req, Cb &&cb) {
            Auth u;
            if (!guard(req, cb, u, kStudent)) return;
            long long aid = 0;
            if (!eq::parseId(req->getParameter("id"), aid)) { cb(redirect("/courses")); return; }
            auto lang = detectLang(req);
            auto ctx = makeCtx(req, lang, u);
            std::string aids = std::to_string(aid), uid = std::to_string(u.id);
            auto shared = std::make_shared<Cb>(std::move(cb));
            app().getDbClient()->execSqlAsync(
                "SELECT a.title, s.id AS sid, q.id, q.type::text AS type, q.body, q.options::text AS options, "
                "q.max_score::float8 AS max_score, an.answer_text, "
                "COALESCE(r.final_score, CASE WHEN g.status IN ('final', 'auto_graded') THEN g.auto_score END)::float8 AS score "
                "FROM questions q JOIN assessments a ON a.id = q.assessment_id "
                "LEFT JOIN submissions s ON s.assessment_id = q.assessment_id AND s.student_id = $2::bigint "
                "LEFT JOIN answers an ON an.submission_id = s.id AND an.question_id = q.id "
                "LEFT JOIN grades g ON g.answer_id = an.id "
                "LEFT JOIN LATERAL (SELECT final_score FROM reviews WHERE grade_id = g.id ORDER BY reviewed_at DESC LIMIT 1) r ON TRUE "
                "WHERE q.assessment_id = $1::bigint ORDER BY q.position, q.id",
                [shared, ctx, lang, aids](const orm::Result &r) {
                    if (r.empty() || r[0]["sid"].isNull()) { (*shared)(redirect("/assessment?id=" + aids)); return; }
                    std::vector<eq::ResultRow> rows;
                    for (const auto &row : r) {
                        eq::ResultRow x;
                        x.q = toQuestion(row, false);
                        x.answer = textOrEmpty(row["answer_text"]);
                        x.hasScore = !row["score"].isNull();
                        if (x.hasScore) x.score = row["score"].as<double>();
                        rows.push_back(std::move(x));
                    }
                    (*shared)(htmlResp(lang, eq::resultPage(ctx, r[0]["title"].as<std::string>(), rows)));
                },
                onErr(shared, "/courses"), aids, uid);
        },
        {Get});

    // ---------------- GET /assessment/submissions?id= ----------------
    app().registerHandler(
        "/assessment/submissions",
        [](const HttpRequestPtr &req, Cb &&cb) {
            Auth u;
            if (!guard(req, cb, u, kTeacher | kAdmin)) return;
            long long aid = 0;
            if (!eq::parseId(req->getParameter("id"), aid)) { cb(redirect("/courses")); return; }
            auto lang = detectLang(req);
            auto ctx = makeCtx(req, lang, u);
            std::string aids = std::to_string(aid);
            auto shared = std::make_shared<Cb>(std::move(cb));
            auto fwdReq = req;
            app().getDbClient()->execSqlAsync(
                "SELECT a.title, c.teacher_id, "
                "(SELECT COALESCE(SUM(q.max_score), 0)::float8 FROM questions q WHERE q.assessment_id = a.id) AS max_total "
                "FROM assessments a JOIN courses c ON c.id = a.course_id WHERE a.id = $1::bigint",
                [shared, ctx, lang, u, aid, aids, fwdReq](const orm::Result &r) {
                    if (r.empty()) { (*shared)(redirect("/courses")); return; }
                    if (!isManagerOf(u, r[0]["teacher_id"].as<int64_t>())) { (*shared)(forbidden(fwdReq, lang, u)); return; }
                    std::string title = r[0]["title"].as<std::string>();
                    double maxTotal = r[0]["max_total"].as<double>();
                    app().getDbClient()->execSqlAsync(
                        "SELECT u.full_name, u.email, s.status::text AS status, "
                        "COALESCE(SUM(COALESCE(r.final_score, CASE WHEN g.status IN ('final', 'auto_graded') THEN g.auto_score END)), 0)::float8 AS score, "
                        "COUNT(*) FILTER (WHERE r.final_score IS NULL AND g.status IN ('needs_review', 'in_review', 'disputed')) AS pending "
                        "FROM submissions s JOIN users u ON u.id = s.student_id "
                        "JOIN answers an ON an.submission_id = s.id JOIN grades g ON g.answer_id = an.id "
                        "LEFT JOIN LATERAL (SELECT final_score FROM reviews WHERE grade_id = g.id ORDER BY reviewed_at DESC LIMIT 1) r ON TRUE "
                        "WHERE s.assessment_id = $1::bigint GROUP BY s.id, u.full_name, u.email, s.status ORDER BY u.full_name",
                        [shared, ctx, lang, aid, title, maxTotal](const orm::Result &sr) {
                            std::vector<eq::SubRow> rows;
                            for (const auto &row : sr) {
                                eq::SubRow x;
                                x.name = row["full_name"].as<std::string>();
                                x.email = row["email"].as<std::string>();
                                x.status = row["status"].as<std::string>();
                                x.score = row["score"].as<double>();
                                x.pending = row["pending"].as<int64_t>();
                                rows.push_back(std::move(x));
                            }
                            (*shared)(htmlResp(lang, eq::submissionsPage(ctx, aid, title, rows, maxTotal)));
                        },
                        onErr(shared, "/courses"), std::string(aids));
                },
                onErr(shared, "/courses"), std::string(aids));
        },
        {Get});
}
