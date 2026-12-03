#include <cassert>
#include <iostream>

#include "grading.h"
#include "pages.h"

using namespace eq;

int main() {
    // --- grading ---
    auto g = gradeAnswer("mcq", "1", "1", 2);
    assert(g.hasScore && g.score == 2 && g.status == "final");
    g = gradeAnswer("mcq", "0", "1", 2);
    assert(g.hasScore && g.score == 0 && g.status == "final");
    g = gradeAnswer("true_false", " TRUE ", "true", 1);
    assert(g.score == 1);
    g = gradeAnswer("short", "  PARIS ", "Paris|باريس", 1);
    assert(g.score == 1 && g.status == "final");
    g = gradeAnswer("short", "باريس", "Paris|باريس", 1);
    assert(g.score == 1);
    g = gradeAnswer("short", "London", "Paris", 1);
    assert(g.score == 0 && g.status == "needs_review" && g.hasConf && g.conf < 1);
    g = gradeAnswer("essay", "some text", "", 5);
    assert(!g.hasScore && !g.hasConf && g.status == "needs_review");
    g = gradeAnswer("essay", "   ", "", 5);
    assert(g.hasScore && g.score == 0 && g.status == "final");  // unanswered
    g = gradeAnswer("mcq", "", "1", 1);
    assert(g.score == 0 && g.status == "final");

    // Arabic normalisation: alef forms, diacritics, ta marbuta, Arabic-Indic digits
    assert(normText("أحمد") == normText("احمد"));
    assert(normText("مَدرَسة") == normText("مدرسه"));
    assert(normText("١٢٣") == "123");
    assert(normText("  A   b  ") == "a b");

    // --- pages ---
    PageCtx c;
    c.loggedIn = true;
    c.csrf = "tok123";
    CourseRow course;
    course.id = 7;
    course.code = "CS<1>";
    course.titleAr = "<script>alert(1)</script>";
    course.titleEn = "Intro";
    course.teacher = "T \"x\"";
    for (const char *lang : {"ar", "en"}) {
        c.lang = lang;
        auto p = coursesPage(c, true, false, {course}, "created");
        assert(p.find("<script>alert") == std::string::npos);
        assert(p.find("&lt;script&gt;") != std::string::npos || std::string(lang) == "en");
        assert(p.find("name=\"csrf\" value=\"tok123\"") != std::string::npos);
        coursesPage(c, false, true, {}, "nonsense<script>");
        assert(msgBox(lang, "<img src=x>").find("<img") == std::string::npos);

        AssessRow a;
        a.id = 3; a.title = "<b>Mid</b>"; a.published = true; a.nq = 2;
        auto cp = coursePage(c, course, {a}, true, false, false, "");
        assert(cp.find("<b>Mid</b>") == std::string::npos);
        assert(cp.find("/assessment/manage?id=3") != std::string::npos);
        cp = coursePage(c, course, {a}, false, true, true, "");
        assert(cp.find("/assessment?id=3") != std::string::npos);
        a.submitted = true;
        cp = coursePage(c, course, {a}, false, true, true, "");
        assert(cp.find("/result?id=3") != std::string::npos);
        cp = coursePage(c, course, {}, false, true, false, "");
        assert(cp.find("/courses/enroll") != std::string::npos);

        QuestionRow q1; q1.id = 11; q1.type = "mcq"; q1.body = "Pick <i>B</i>"; q1.options = {"A", "B<", "C"}; q1.correct = "1"; q1.maxScore = 1;
        QuestionRow q2; q2.id = 12; q2.type = "true_false"; q2.body = "tf"; q2.correct = "true";
        QuestionRow q3; q3.id = 13; q3.type = "short"; q3.body = "s"; q3.correct = "Paris|باريس";
        QuestionRow q4; q4.id = 14; q4.type = "essay"; q4.body = "e"; q4.maxScore = 5;
        auto mp = managePage(c, 3, "Quiz", 7, false, 30, 0.75, 0, {q1, q2, q3, q4}, "saved");
        assert(mp.find("/questions/new") != std::string::npos);
        assert(mp.find("<i>B</i>") == std::string::npos);
        assert(mp.find("B&lt;") != std::string::npos);
        mp = managePage(c, 3, "Quiz", 7, true, 0, 0.75, 2, {q1}, "");
        assert(mp.find("/questions/new") == std::string::npos);  // locked once published

        auto tp = takePage(c, 3, "Quiz", 30, {q1, q2, q3, q4});
        assert(tp.find("name=\"q_11\"") != std::string::npos && tp.find("name=\"q_14\"") != std::string::npos);
        assert(tp.find("Paris") == std::string::npos);  // correct answers never leak to students

        ResultRow r1; r1.q = q1; r1.answer = "1"; r1.hasScore = true; r1.score = 1;
        ResultRow r2; r2.q = q4; r2.answer = "my essay"; r2.hasScore = false;
        r1.gradeId = 21; r1.status = "final";
        r2.gradeId = 22; r2.status = "needs_review";
        auto rp = resultPage(c, 3, "Quiz", {r1, r2}, "");
        assert(rp.find("1 / 6") != std::string::npos);
        assert(rp.find("Paris") == std::string::npos);
        // dispute form only for final, never-disputed grades
        assert(rp.find("name=\"grade_id\" value=\"21\"") != std::string::npos);
        assert(rp.find("name=\"grade_id\" value=\"22\"") == std::string::npos);
        r1.wasDisputed = true;
        assert(resultPage(c, 3, "Quiz", {r1}, "").find("/grades/dispute") == std::string::npos);
        r1.wasDisputed = false; r1.status = "disputed";
        assert(resultPage(c, 3, "Quiz", {r1}, "").find("/grades/dispute") == std::string::npos);
        r1.status = "final"; r1.notes = "<b>good</b>";
        auto np = resultPage(c, 3, "Quiz", {r1}, "dispute_sent");
        assert(np.find("<b>good</b>") == std::string::npos && np.find("&lt;b&gt;good") != std::string::npos);
        assert(np.find("alert ok") != std::string::npos);

        // review queue + review page
        QueueRow qr; qr.gradeId = 5; qr.status = "disputed"; qr.type = "essay"; qr.body = "<i>x</i>"; qr.course = "C"; qr.assessment = "A<"; qr.student = "S";
        auto qp = queuePage(c, {qr}, {}, "reviewed");
        assert(qp.find("/review?id=5") != std::string::npos && qp.find("<i>x</i>") == std::string::npos);
        assert(queuePage(c, {}, {}, "").find("review_queue") == std::string::npos);
        QueueRow spotRow = qr; spotRow.gradeId = 99; spotRow.status = "auto_graded";
        auto sq = queuePage(c, {}, {spotRow}, "");
        assert(sq.find("/review?id=99") != std::string::npos && sq.find(tr3(lang, "spot_check")) != std::string::npos);
        ReviewDetail d; d.gradeId = 5; d.assessId = 3; d.status = "disputed"; d.student = "S<1>"; d.assessTitle = "T"; d.answer = "<script>x</script>";
        d.q = q4; d.disputeReason = "unfair <b>"; d.hasAuto = true; d.autoScore = 0; d.hasPrev = true; d.prevScore = 2; d.prevNotes = "n";
        auto vp = reviewPage(c, d, true, "");
        assert(vp.find("/review/submit") != std::string::npos && vp.find("<script>x") == std::string::npos && vp.find("unfair <b>") == std::string::npos);
        assert(vp.find("name=\"final_score\"") != std::string::npos);
        vp = reviewPage(c, d, false, "");
        assert(vp.find("/review/submit") == std::string::npos);
        assert(shorten("abcdef", 3) == "abc…");
        std::string ar = "مرحبا بالعالم";
        auto sh = shorten(ar, 5);  // must not cut inside a 2-byte character
        for (size_t i = 0; i + 1 < sh.size(); ++i) assert(!((static_cast<unsigned char>(sh[i]) & 0xC0) == 0xC0 && (static_cast<unsigned char>(sh[i + 1]) & 0xC0) != 0x80));

        SubRow s1; s1.name = "S<1>"; s1.email = "s@x.io"; s1.score = 3; s1.pending = 1;
        auto sp = submissionsPage(c, 3, "Quiz", {s1}, 4);
        assert(sp.find("3 / 4") != std::string::npos && sp.find("S<1>") == std::string::npos);

        // AI-graded answers: badge, AI feedback visible, dispute allowed
        ResultRow ai; ai.q = q4; ai.answer = "essay"; ai.hasScore = true; ai.score = 4; ai.gradeId = 31; ai.status = "auto_graded"; ai.aiFeedback = "Nice <b>work</b>";
        auto ap = resultPage(c, 3, "Quiz", {ai}, "");
        assert(ap.find("name=\"grade_id\" value=\"31\"") != std::string::npos);
        assert(ap.find("Nice &lt;b&gt;work&lt;/b&gt;") != std::string::npos && ap.find("<b>work</b>") == std::string::npos);
        ai.status = "needs_review"; ai.hasScore = false; ai.aiFeedback = "hidden suggestion";
        assert(resultPage(c, 3, "Quiz", {ai}, "").find("hidden suggestion") == std::string::npos);   // suggestions stay private until graded
        assert(ap.find("/recommendations/generate") != std::string::npos);

        // assistant + recommendations pages
        std::vector<ChatRow> chat{{"user", "hi <script>"}, {"assistant", "Hello *there*"}};
        auto cp2 = assistantPage(c, chat, true, "");
        assert(cp2.find("<script>") == std::string::npos && cp2.find("/assistant/ask") != std::string::npos && cp2.find("/assistant/new") != std::string::npos);
        assert(cp2.find("alert err") == std::string::npos);
        assert(assistantPage(c, {}, false, "rate_limited").find("alert err") != std::string::npos);
        RecRow rec; rec.content = "Review <i>recursion</i>"; rec.reason = "2 / 3"; rec.assessment = "Quiz"; rec.day = "2026-12-02";
        auto rp2 = recommendationsPage(c, {rec}, "rec_saved");
        assert(rp2.find("<i>recursion</i>") == std::string::npos && rp2.find("alert ok") != std::string::npos);
        assert(recommendationsPage(c, {}, "").find(tr3(lang, "rec_none")) != std::string::npos);
    }
    assert(fmtNum(3) == "3" && fmtNum(2.5) == "2.5" && fmtNum(0.75) == "0.75");
    std::cout << "ALL UNIT TESTS PASSED\n";
}
