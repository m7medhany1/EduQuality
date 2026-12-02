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
        auto rp = resultPage(c, "Quiz", {r1, r2});
        assert(rp.find("1 / 6") != std::string::npos);
        assert(rp.find("Paris") == std::string::npos);

        SubRow s1; s1.name = "S<1>"; s1.email = "s@x.io"; s1.score = 3; s1.pending = 1;
        auto sp = submissionsPage(c, 3, "Quiz", {s1}, 4);
        assert(sp.find("3 / 4") != std::string::npos && sp.find("S<1>") == std::string::npos);
    }
    assert(fmtNum(3) == "3" && fmtNum(2.5) == "2.5" && fmtNum(0.75) == "0.75");
    std::cout << "ALL UNIT TESTS PASSED\n";
}
