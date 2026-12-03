// EduQuality - Phase 5: AI essay grading, chat assistant and study recommendations.
// AI is optional: without AI_API_KEY essays simply wait for a teacher, and recommendations fall back to simple rules.
#include <drogon/drogon.h>
#include <json/json.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "ai.h"
#include "ai_logic.h"
#include "pages.h"
#include "routes.h"
#include "routes_util.h"
#include "security.h"
#include "web.h"

using namespace ru;

namespace {

std::string fmt2(double v) {
    char b[24];
    std::snprintf(b, sizeof b, "%.2f", v);
    return b;
}

// Stores the AI result. The grade is finalized automatically only when AI_AUTOGRADE is on AND confidence >= the
// assessment's review_threshold; otherwise it stays in the teacher's queue with the AI score as a suggestion.
void applyAiGrade(const std::string &gid, const eq::AiGrade &g) {
    std::string score = fmt2(g.score), conf = fmt2(g.confidence), flag = boolStr(ai::autoGradeEnabled()), fb = g.feedback, id = gid;
    app().getDbClient()->execSqlAsync(
        "WITH up AS ("
        "  UPDATE grades gr SET auto_score = $2::numeric, confidence = $3::numeric, ai_feedback = NULLIF($4::text, ''), "
        "    status = CASE WHEN $5::boolean AND $3::numeric >= a.review_threshold THEN 'auto_graded'::grade_status ELSE gr.status END "
        "  FROM answers an JOIN submissions s ON s.id = an.submission_id JOIN assessments a ON a.id = s.assessment_id "
        "  WHERE gr.id = $1::bigint AND an.id = gr.answer_id AND gr.status = 'needs_review' AND gr.auto_score IS NULL "
        "  RETURNING s.id AS sid, gr.id AS gid, gr.status::text AS new_status"
        "), sb AS ("
        "  UPDATE submissions SET status = 'graded' WHERE id IN (SELECT sid FROM up) AND NOT EXISTS ("
        "    SELECT 1 FROM grades g2 JOIN answers a2 ON a2.id = g2.answer_id WHERE a2.submission_id = submissions.id "
        "      AND g2.status IN ('needs_review', 'in_review', 'disputed') "
        "      AND g2.id NOT IN (SELECT gid FROM up WHERE new_status = 'auto_graded')) "
        "  RETURNING id"
        ") SELECT gid FROM up",
        [](const orm::Result &) {},
        [](const orm::DrogonDbException &e) { LOG_ERROR << "storing AI grade failed: " << e.base().what(); },
        id, score, conf, fb, flag);
}

void gradeOne(const std::string &gid, const std::string &body, const std::string &rubric, const std::string &model, double maxScore,
              const std::string &answer, const std::string &lang) {
    std::vector<eq::ChatMsg> msgs;
    msgs.push_back(eq::ChatMsg{"user", eq::gradingUserPrompt(body, rubric, model, maxScore, answer)});
    ai::complete(eq::gradingSystemPrompt(lang), msgs, 500, [gid, maxScore](bool ok, std::string text) {
        if (!ok) return;  // the essay stays in the teacher's queue
        eq::AiGrade g;
        if (!eq::parseAiGrade(text, maxScore, g)) {
            LOG_WARN << "AI grading reply was unusable for grade " << gid;
            return;
        }
        applyAiGrade(gid, g);
    });
}

}  // namespace

// Called right after a submission is stored. Fire-and-forget: the student is not kept waiting.
void scheduleEssayGrading(long long assessmentId, long long studentId, const std::string &lang) {
    if (!ai::enabled()) return;
    std::string aids = std::to_string(assessmentId), uids = std::to_string(studentId), lg = lang;
    app().getDbClient()->execSqlAsync(
        "SELECT gr.id AS gid, q.body, q.rubric, q.correct_answer, q.max_score::float8 AS max_score, an.answer_text "
        "FROM grades gr JOIN answers an ON an.id = gr.answer_id JOIN questions q ON q.id = an.question_id "
        "JOIN submissions s ON s.id = an.submission_id "
        "WHERE s.assessment_id = $1::bigint AND s.student_id = $2::bigint AND q.type = 'essay' "
        "AND gr.status = 'needs_review' AND gr.auto_score IS NULL AND NULLIF(btrim(an.answer_text), '') IS NOT NULL",
        [lg](const orm::Result &r) {
            for (const auto &row : r)
                gradeOne(std::to_string(row["gid"].as<int64_t>()), row["body"].as<std::string>(), textOrEmpty(row["rubric"]),
                         textOrEmpty(row["correct_answer"]), row["max_score"].as<double>(), textOrEmpty(row["answer_text"]), lg);
        },
        [](const orm::DrogonDbException &e) { LOG_ERROR << "AI grading lookup failed: " << e.base().what(); }, aids, uids);
}

void registerAiRoutes() {
    // ---------------- GET /assistant ----------------
    app().registerHandler(
        "/assistant",
        [](const HttpRequestPtr &req, Cb &&cb) {
            Auth u;
            if (!guard(req, cb, u, kStudent | kTeacher | kAdmin)) return;
            auto lang = detectLang(req);
            auto ctx = makeCtx(req, lang, u);
            std::string msg = req->getParameter("msg"), uid = std::to_string(u.id);
            auto shared = std::make_shared<Cb>(std::move(cb));
            app().getDbClient()->execSqlAsync(
                "SELECT sender, content FROM (SELECT id, sender, content FROM ai_messages WHERE chat_id = "
                "(SELECT id FROM ai_chats WHERE user_id = $1::bigint ORDER BY id DESC LIMIT 1) ORDER BY id DESC LIMIT 100) t ORDER BY id",
                [shared, ctx, lang, msg](const orm::Result &r) {
                    std::vector<eq::ChatRow> rows;
                    for (const auto &row : r) rows.push_back({row["sender"].as<std::string>(), row["content"].as<std::string>()});
                    (*shared)(htmlResp(lang, eq::assistantPage(ctx, rows, ai::enabled(), msg)));
                },
                onErr(shared, "/dashboard"), uid);
        },
        {Get});

    // ---------------- POST /assistant/new ----------------
    app().registerHandler(
        "/assistant/new",
        [](const HttpRequestPtr &req, Cb &&cb) {
            Auth u;
            if (!guardPost(req, cb, u, kStudent | kTeacher | kAdmin, "/assistant?msg=invalid")) return;
            std::string uid = std::to_string(u.id);
            auto shared = std::make_shared<Cb>(std::move(cb));
            app().getDbClient()->execSqlAsync("INSERT INTO ai_chats (user_id) VALUES ($1::bigint)",
                                              [shared](const orm::Result &) { (*shared)(redirect("/assistant")); },
                                              onErr(shared, "/assistant"), uid);
        },
        {Post});

    // ---------------- POST /assistant/ask ----------------
    app().registerHandler(
        "/assistant/ask",
        [](const HttpRequestPtr &req, Cb &&cb) {
            Auth u;
            if (!guardPost(req, cb, u, kStudent | kTeacher | kAdmin, "/assistant?msg=invalid")) return;
            std::string text = eq::trim(req->getParameter("message"));
            text.erase(std::remove(text.begin(), text.end(), '\0'), text.end());
            if (text.empty() || text.size() > 2000) { cb(redirect("/assistant?msg=empty")); return; }
            if (!ai::enabled()) { cb(redirect("/assistant?msg=ai_off")); return; }
            std::string uid = std::to_string(u.id), role = u.role, lang = detectLang(req), limit = "30";  // 30 messages per user per hour
            auto shared = std::make_shared<Cb>(std::move(cb));
            const std::string errUrl = "/assistant?msg=ai_error";
            // 1) latest chat (create one if none)
            app().getDbClient()->execSqlAsync(
                "WITH c AS (SELECT id FROM ai_chats WHERE user_id = $1::bigint ORDER BY id DESC LIMIT 1), "
                "n AS (INSERT INTO ai_chats (user_id) SELECT $1::bigint WHERE NOT EXISTS (SELECT 1 FROM c) RETURNING id) "
                "SELECT id FROM c UNION ALL SELECT id FROM n",
                [shared, text, uid, role, lang, limit, errUrl](const orm::Result &cr) {
                    if (cr.empty()) { (*shared)(redirect(errUrl)); return; }
                    std::string cid = std::to_string(cr[0]["id"].as<int64_t>());
                    // 2) store the user message unless the hourly limit is reached
                    app().getDbClient()->execSqlAsync(
                        "INSERT INTO ai_messages (chat_id, sender, content) SELECT $1::bigint, 'user', $2::text "
                        "WHERE (SELECT COUNT(*) FROM ai_messages m JOIN ai_chats c ON c.id = m.chat_id "
                        "WHERE c.user_id = $3::bigint AND m.sender = 'user' AND m.created_at > now() - interval '1 hour') < $4::int "
                        "RETURNING id",
                        [shared, cid, role, lang, errUrl](const orm::Result &ir) {
                            if (ir.empty()) { (*shared)(redirect("/assistant?msg=rate_limited")); return; }
                            // 3) recent context
                            app().getDbClient()->execSqlAsync(
                                "SELECT sender, content FROM (SELECT id, sender, content FROM ai_messages WHERE chat_id = $1::bigint "
                                "ORDER BY id DESC LIMIT 10) t ORDER BY id",
                                [shared, cid, role, lang, errUrl](const orm::Result &mr) {
                                    std::vector<eq::ChatMsg> msgs;
                                    for (const auto &row : mr)
                                        msgs.push_back(eq::ChatMsg{row["sender"].as<std::string>() == "user" ? "user" : "assistant", row["content"].as<std::string>()});
                                    msgs = eq::normalizeMessages(msgs);
                                    // 4) ask the model, 5) store and show the reply
                                    ai::complete(eq::chatSystemPrompt(role, lang), msgs, 800, [shared, cid, errUrl](bool ok, std::string reply) {
                                        if (!ok || reply.empty()) { (*shared)(redirect(errUrl)); return; }
                                        reply = eq::cutUtf8(reply, 8000);
                                        app().getDbClient()->execSqlAsync(
                                            "INSERT INTO ai_messages (chat_id, sender, content) VALUES ($1::bigint, 'assistant', $2::text)",
                                            [shared](const orm::Result &) { (*shared)(redirect("/assistant")); }, onErr(shared, errUrl),
                                            std::string(cid), reply);
                                    });
                                },
                                onErr(shared, errUrl), std::string(cid));
                        },
                        onErr(shared, errUrl), std::string(cid), std::string(text), std::string(uid), std::string(limit));
                },
                onErr(shared, errUrl), uid);
        },
        {Post});

    // ---------------- GET /recommendations ----------------
    app().registerHandler(
        "/recommendations",
        [](const HttpRequestPtr &req, Cb &&cb) {
            Auth u;
            if (!guard(req, cb, u, kStudent)) return;
            auto lang = detectLang(req);
            auto ctx = makeCtx(req, lang, u);
            std::string msg = req->getParameter("msg"), uid = std::to_string(u.id);
            auto shared = std::make_shared<Cb>(std::move(cb));
            app().getDbClient()->execSqlAsync(
                "SELECT r.content, r.reason, a.title AS atitle, r.created_at::date::text AS day "
                "FROM recommendations r LEFT JOIN assessments a ON a.id = r.assessment_id "
                "WHERE r.user_id = $1::bigint ORDER BY r.created_at DESC, r.id LIMIT 50",
                [shared, ctx, lang, msg](const orm::Result &r) {
                    std::vector<eq::RecRow> rows;
                    for (const auto &row : r) {
                        eq::RecRow x;
                        x.content = row["content"].as<std::string>();
                        x.reason = textOrEmpty(row["reason"]);
                        x.assessment = textOrEmpty(row["atitle"]);
                        x.day = row["day"].as<std::string>();
                        rows.push_back(std::move(x));
                    }
                    (*shared)(htmlResp(lang, eq::recommendationsPage(ctx, rows, msg)));
                },
                onErr(shared, "/dashboard"), uid);
        },
        {Get});

    // ---------------- POST /recommendations/generate ----------------
    app().registerHandler(
        "/recommendations/generate",
        [](const HttpRequestPtr &req, Cb &&cb) {
            Auth u;
            if (!guardPost(req, cb, u, kStudent, "/courses?msg=invalid")) return;
            long long aid = 0;
            if (!eq::parseId(req->getParameter("assessment_id"), aid)) { cb(redirect("/courses?msg=invalid")); return; }
            std::string aids = std::to_string(aid), uid = std::to_string(u.id), lang = detectLang(req);
            auto shared = std::make_shared<Cb>(std::move(cb));
            app().getDbClient()->execSqlAsync(
                "SELECT q.body, q.max_score::float8 AS max_score, "
                "COALESCE(r.final_score, CASE WHEN g.status IN ('final', 'auto_graded', 'disputed') THEN g.auto_score END)::float8 AS score "
                "FROM submissions s JOIN answers an ON an.submission_id = s.id JOIN questions q ON q.id = an.question_id "
                "JOIN grades g ON g.answer_id = an.id "
                "LEFT JOIN LATERAL (SELECT final_score FROM reviews WHERE grade_id = g.id ORDER BY reviewed_at DESC LIMIT 1) r ON TRUE "
                "WHERE s.assessment_id = $1::bigint AND s.student_id = $2::bigint ORDER BY q.position, q.id",
                [shared, aids, uid, lang](const orm::Result &r) {
                    if (r.empty()) { (*shared)(redirect("/courses")); return; }
                    struct Weak { std::string body; double score, max; };
                    std::vector<Weak> weak;
                    for (const auto &row : r) {
                        if (row["score"].isNull()) continue;
                        double sc = row["score"].as<double>(), mx = row["max_score"].as<double>();
                        if (sc < mx) weak.push_back({row["body"].as<std::string>(), sc, mx});
                    }
                    if (weak.empty()) { (*shared)(redirect("/result?id=" + aids + "&msg=no_weak")); return; }
                    if (weak.size() > 8) weak.resize(8);

                    // Saves [(content, reason)] atomically, replacing older recommendations of the same assessment.
                    auto store = [shared, aids, uid](const std::vector<std::pair<std::string, std::string>> &items) {
                        Json::Value arr(Json::arrayValue);
                        for (const auto &it : items) {
                            Json::Value j;
                            j["content"] = it.first;
                            j["reason"] = it.second;
                            arr.append(j);
                        }
                        Json::StreamWriterBuilder w;
                        w["indentation"] = "";
                        std::string js = Json::writeString(w, arr);
                        app().getDbClient()->execSqlAsync(
                            "WITH del AS (DELETE FROM recommendations WHERE user_id = $1::bigint AND assessment_id = $2::bigint RETURNING id) "
                            "INSERT INTO recommendations (user_id, assessment_id, content, reason) "
                            "SELECT $1::bigint, $2::bigint, x.content, NULLIF(x.reason, '') "
                            "FROM jsonb_to_recordset($3::jsonb) AS x(content text, reason text) RETURNING id",
                            [shared](const orm::Result &) { (*shared)(redirect("/recommendations?msg=rec_saved")); },
                            onErr(shared, "/courses?msg=invalid"), std::string(aids), std::string(uid), js);
                    };

                    // Rule-based fallback (also used when the AI is off or fails).
                    std::vector<std::pair<std::string, std::string>> fallback;
                    for (size_t i = 0; i < weak.size() && i < 5; ++i)
                        fallback.push_back({std::string(lang == "en" ? "Review the topic of this question: " : "راجع موضوع هذا السؤال: ") + eq::shorten(weak[i].body, 120),
                                            eq::fmtNum(weak[i].score) + " / " + eq::fmtNum(weak[i].max)});
                    if (!ai::enabled()) { store(fallback); return; }

                    std::string prompt = "Questions where the student lost points:\n";
                    for (size_t i = 0; i < weak.size(); ++i)
                        prompt += std::to_string(i + 1) + ". " + eq::cutUtf8(weak[i].body, 400) + " (score " + eq::fmtNum(weak[i].score) + " / " + eq::fmtNum(weak[i].max) + ")\n";
                    std::vector<eq::ChatMsg> msgs;
                    msgs.push_back(eq::ChatMsg{"user", prompt});
                    ai::complete(eq::recommendSystemPrompt(lang), msgs, 500, [store, fallback, lang](bool ok, std::string text) {
                        std::vector<std::string> tips;
                        if (ok) tips = eq::parseTips(text);
                        if (tips.empty()) { store(fallback); return; }
                        const std::string reason = lang == "en" ? "Based on questions where you lost points" : "بناءً على أسئلة فقدت فيها درجات";
                        std::vector<std::pair<std::string, std::string>> items;
                        for (const auto &t : tips) items.push_back({t, reason});
                        store(items);
                    });
                },
                onErr(shared, "/courses"), aids, uid);
        },
        {Post});
}
