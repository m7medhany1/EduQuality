// EduQuality - Phase 4: human review queue and student disputes.
// All SQL parameters are strings cast in SQL (same convention as courses.cc).
#include <drogon/drogon.h>

#include <string>
#include <vector>

#include "pages.h"
#include "routes.h"
#include "routes_util.h"
#include "security.h"
#include "web.h"

using namespace ru;

namespace {

const char *kQueueSelect =
    "SELECT gr.id AS gid, gr.status::text AS status, q.type::text AS type, q.body, c.title_ar, c.title_en, a.title AS atitle, u.full_name AS student "
    "FROM grades gr JOIN answers an ON an.id = gr.answer_id "
    "JOIN questions q ON q.id = an.question_id "
    "JOIN submissions s ON s.id = an.submission_id "
    "JOIN assessments a ON a.id = s.assessment_id "
    "JOIN courses c ON c.id = a.course_id "
    "JOIN users u ON u.id = s.student_id ";

std::vector<eq::QueueRow> toQueueRows(const orm::Result &r, const std::string &lang) {
    std::vector<eq::QueueRow> rows;
    for (const auto &row : r) {
        eq::QueueRow x;
        x.gradeId = row["gid"].as<int64_t>();
        x.status = row["status"].as<std::string>();
        x.type = row["type"].as<std::string>();
        x.body = row["body"].as<std::string>();
        x.course = row[std::string(lang == "en" ? "title_en" : "title_ar")].as<std::string>();
        x.assessment = row["atitle"].as<std::string>();
        x.student = row["student"].as<std::string>();
        rows.push_back(std::move(x));
    }
    return rows;
}

}  // namespace

void registerReviewRoutes() {
    // ---------------- GET /reviews : pending queue + spot-check sample ----------------
    app().registerHandler(
        "/reviews",
        [](const HttpRequestPtr &req, Cb &&cb) {
            Auth u;
            if (!guard(req, cb, u, kTeacher | kAdmin)) return;
            auto lang = detectLang(req);
            auto ctx = makeCtx(req, lang, u);
            std::string msg = req->getParameter("msg");
            std::string uid = std::to_string(u.id), all = boolStr(u.role == "admin");
            auto shared = std::make_shared<Cb>(std::move(cb));
            app().getDbClient()->execSqlAsync(
                std::string(kQueueSelect) +
                    "WHERE gr.status IN ('needs_review', 'in_review', 'disputed') AND ($2::boolean OR c.teacher_id = $1::bigint) "
                    "ORDER BY (gr.status = 'disputed') DESC, s.submitted_at, gr.id LIMIT 200",
                [shared, ctx, lang, msg, uid, all](const orm::Result &r) {
                    auto rows = toQueueRows(r, lang);
                    // Responsible AI use: show a sample of answers the AI graded on its own so teachers can spot-check them.
                    app().getDbClient()->execSqlAsync(
                        std::string(kQueueSelect) +
                            "WHERE gr.status = 'auto_graded' AND ($2::boolean OR c.teacher_id = $1::bigint) ORDER BY gr.id DESC LIMIT 20",
                        [shared, ctx, lang, msg, rows](const orm::Result &sr) {
                            (*shared)(htmlResp(lang, eq::queuePage(ctx, rows, toQueueRows(sr, lang), msg)));
                        },
                        onErr(shared, "/dashboard"), std::string(uid), std::string(all));
                },
                onErr(shared, "/dashboard"), uid, all);
        },
        {Get});

    // ---------------- GET /review?id= : one answer ----------------
    app().registerHandler(
        "/review",
        [](const HttpRequestPtr &req, Cb &&cb) {
            Auth u;
            if (!guard(req, cb, u, kTeacher | kAdmin)) return;
            long long gid = 0;
            if (!eq::parseId(req->getParameter("id"), gid)) { cb(redirect("/reviews")); return; }
            auto lang = detectLang(req);
            auto ctx = makeCtx(req, lang, u);
            std::string msg = req->getParameter("msg"), gids = std::to_string(gid);
            auto shared = std::make_shared<Cb>(std::move(cb));
            auto fwdReq = req;
            app().getDbClient()->execSqlAsync(
                "SELECT gr.id AS gid, gr.status::text AS status, gr.auto_score::float8 AS auto_score, gr.confidence::float8 AS conf, "
                "gr.ai_feedback, gr.dispute_reason, c.teacher_id, a.id AS aid, a.title AS atitle, u.full_name AS student, an.answer_text, "
                "q.id AS id, q.type::text AS type, q.body, q.options::text AS options, q.correct_answer, q.rubric, q.max_score::float8 AS max_score, "
                "rv.final_score::float8 AS prev_score, rv.notes AS prev_notes "
                "FROM grades gr JOIN answers an ON an.id = gr.answer_id "
                "JOIN questions q ON q.id = an.question_id "
                "JOIN submissions s ON s.id = an.submission_id "
                "JOIN assessments a ON a.id = s.assessment_id "
                "JOIN courses c ON c.id = a.course_id "
                "JOIN users u ON u.id = s.student_id "
                "LEFT JOIN LATERAL (SELECT final_score, notes FROM reviews WHERE grade_id = gr.id ORDER BY reviewed_at DESC LIMIT 1) rv ON TRUE "
                "WHERE gr.id = $1::bigint",
                [shared, ctx, lang, msg, u, fwdReq](const orm::Result &r) {
                    if (r.empty()) { (*shared)(redirect("/reviews")); return; }
                    const auto &row = r[0];
                    if (!isManagerOf(u, row["teacher_id"].as<int64_t>())) { (*shared)(forbidden(fwdReq, lang, u)); return; }
                    eq::ReviewDetail d;
                    d.gradeId = row["gid"].as<int64_t>();
                    d.assessId = row["aid"].as<int64_t>();
                    d.status = row["status"].as<std::string>();
                    d.student = row["student"].as<std::string>();
                    d.assessTitle = row["atitle"].as<std::string>();
                    d.answer = textOrEmpty(row["answer_text"]);
                    d.aiFeedback = textOrEmpty(row["ai_feedback"]);
                    d.disputeReason = textOrEmpty(row["dispute_reason"]);
                    d.q = toQuestion(row, true);
                    if (!row["auto_score"].isNull()) { d.hasAuto = true; d.autoScore = row["auto_score"].as<double>(); }
                    if (!row["conf"].isNull()) { d.hasConf = true; d.conf = row["conf"].as<double>(); }
                    if (!row["prev_score"].isNull()) {
                        d.hasPrev = true;
                        d.prevScore = row["prev_score"].as<double>();
                        d.prevNotes = textOrEmpty(row["prev_notes"]);
                    }
                    bool canReview = (d.status == "needs_review" || d.status == "in_review" || d.status == "disputed" || d.status == "auto_graded");
                    (*shared)(htmlResp(lang, eq::reviewPage(ctx, d, canReview, msg)));
                },
                onErr(shared, "/reviews"), gids);
        },
        {Get});

    // ---------------- POST /review/submit ----------------
    app().registerHandler(
        "/review/submit",
        [](const HttpRequestPtr &req, Cb &&cb) {
            Auth u;
            if (!guardPost(req, cb, u, kTeacher | kAdmin, "/reviews?msg=invalid")) return;
            long long gid = 0;
            if (!eq::parseId(req->getParameter("grade_id"), gid)) { cb(redirect("/reviews?msg=invalid")); return; }
            std::string gids = std::to_string(gid);
            std::string back = "/review?id=" + gids + "&msg=invalid";
            double score = 0;
            std::string notes = eq::trim(req->getParameter("notes"));
            if (!parseDouble(eq::trim(req->getParameter("final_score")), score) || score < 0 || score > 1000 || notes.size() > 1000) {
                cb(redirect(back));
                return;
            }
            char sbuf[24];
            std::snprintf(sbuf, sizeof sbuf, "%.2f", score);
            std::string scoreStr = sbuf, uid = std::to_string(u.id), admin = boolStr(u.role == "admin");
            auto shared = std::make_shared<Cb>(std::move(cb));
            // One atomic statement: authorize + range-check + insert review + finalize grade + close submission if nothing is pending.
            app().getDbClient()->execSqlAsync(
                "WITH tg AS ("
                "  SELECT gr.id AS gid, an.submission_id AS sid "
                "  FROM grades gr JOIN answers an ON an.id = gr.answer_id "
                "  JOIN questions q ON q.id = an.question_id "
                "  JOIN submissions s ON s.id = an.submission_id "
                "  JOIN assessments a ON a.id = s.assessment_id "
                "  JOIN courses c ON c.id = a.course_id "
                "  WHERE gr.id = $1::bigint AND gr.status IN ('needs_review', 'in_review', 'disputed', 'auto_graded') "
                "    AND ($4::boolean OR c.teacher_id = $3::bigint) "
                "    AND $2::numeric BETWEEN 0 AND q.max_score "
                "  FOR UPDATE OF gr"
                "), rv AS ("
                "  INSERT INTO reviews (grade_id, reviewer_id, final_score, notes) "
                "  SELECT gid, $3::bigint, $2::numeric, NULLIF($5::text, '') FROM tg RETURNING grade_id"
                "), up AS ("
                "  UPDATE grades SET status = 'final' WHERE id IN (SELECT grade_id FROM rv) RETURNING id"
                "), sb AS ("
                "  UPDATE submissions SET status = 'graded' "
                "  WHERE id IN (SELECT sid FROM tg) AND NOT EXISTS ("
                "    SELECT 1 FROM grades g2 JOIN answers a2 ON a2.id = g2.answer_id "
                "    WHERE a2.submission_id = submissions.id AND g2.status IN ('needs_review', 'in_review', 'disputed') "
                "      AND g2.id NOT IN (SELECT gid FROM tg)) "
                "  RETURNING id"
                ") SELECT id FROM up",
                [shared, gids](const orm::Result &r) {
                    (*shared)(redirect(r.empty() ? "/review?id=" + gids + "&msg=invalid" : "/reviews?msg=reviewed"));
                },
                onErr(shared, back), gids, scoreStr, uid, admin, notes);
        },
        {Post});

    // ---------------- POST /grades/dispute (student) ----------------
    app().registerHandler(
        "/grades/dispute",
        [](const HttpRequestPtr &req, Cb &&cb) {
            Auth u;
            if (!guardPost(req, cb, u, kStudent, "/courses?msg=invalid")) return;
            long long gid = 0, aid = 0;
            if (!eq::parseId(req->getParameter("grade_id"), gid) || !eq::parseId(req->getParameter("assessment_id"), aid)) {
                cb(redirect("/courses?msg=invalid"));
                return;
            }
            std::string aids = std::to_string(aid), gids = std::to_string(gid), uid = std::to_string(u.id);
            std::string reason = eq::trim(req->getParameter("reason"));
            if (reason.empty() || reason.size() > 500) { cb(redirect("/result?id=" + aids + "&msg=cannot_dispute")); return; }
            auto shared = std::make_shared<Cb>(std::move(cb));
            // The grade must belong to this student, be final, and never have been disputed before.
            app().getDbClient()->execSqlAsync(
                "WITH d AS ("
                "  UPDATE grades gr SET status = 'disputed', dispute_reason = $3::text, disputed_at = now() "
                "  FROM answers an JOIN submissions s ON s.id = an.submission_id "
                "  WHERE gr.id = $1::bigint AND an.id = gr.answer_id AND s.student_id = $2::bigint "
                "    AND gr.status IN ('final', 'auto_graded') AND gr.disputed_at IS NULL "
                "  RETURNING an.submission_id AS sid"
                "), s2 AS ("
                "  UPDATE submissions SET status = 'submitted' WHERE id IN (SELECT sid FROM d) RETURNING id"
                ") SELECT sid FROM d",
                [shared, aids](const orm::Result &r) {
                    (*shared)(redirect("/result?id=" + aids + (r.empty() ? "&msg=cannot_dispute" : "&msg=dispute_sent")));
                },
                onErr(shared, "/result?id=" + aids + "&msg=cannot_dispute"), gids, uid, reason);
        },
        {Post});
}
