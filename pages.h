// Phase 3 pages: courses, assessments, questions, taking an exam, results. No Drogon dependency.
#pragma once
#include <cctype>
#include <cstdio>

#include "html.h"

namespace eq {

struct CourseRow {
    long long id = 0;
    std::string code, titleAr, titleEn, teacher, description;
    bool enrolled = false;
};
struct AssessRow {
    long long id = 0;
    std::string title;
    int duration = 0;
    bool published = false;
    long long nq = 0;
    bool submitted = false;
};
struct QuestionRow {
    long long id = 0;
    std::string type, body, correct, rubric;
    std::vector<std::string> options;
    double maxScore = 1;
};
struct ResultRow {
    QuestionRow q;
    std::string answer;
    bool hasScore = false;
    double score = 0;
    long long gradeId = 0;
    std::string status;  // final | auto_graded | needs_review | disputed ...
    bool wasDisputed = false;
    std::string notes;       // teacher notes from the latest review
    std::string aiFeedback;  // shown only for AI-graded answers
};
struct ChatRow {
    std::string sender, content;
};
struct RecRow {
    std::string content, reason, assessment, day;
};
struct QueueRow {
    long long gradeId = 0;
    std::string status, type, body, course, assessment, student;
    bool wasDisputed = false;
};
struct ReviewDetail {
    long long gradeId = 0, assessId = 0;
    std::string status, student, assessTitle, answer, aiFeedback, disputeReason, prevNotes;
    QuestionRow q;
    bool hasAuto = false, hasConf = false, hasPrev = false;
    double autoScore = 0, conf = 0, prevScore = 0;
};
struct SubRow {
    std::string name, email, status;
    double score = 0;
    long long pending = 0;
};

inline std::string fmtNum(double v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.2f", v);
    std::string s = buf;
    if (s.find('.') != std::string::npos) {
        while (!s.empty() && s.back() == '0') s.pop_back();
        if (!s.empty() && s.back() == '.') s.pop_back();
    }
    return s;
}

inline std::string tr3(const std::string &lang, const std::string &key) {
    static const std::unordered_map<std::string, std::pair<std::string, std::string>> D = {
        {"new_course", {"إنشاء مقرر جديد", "Create a new course"}},
        {"course_code", {"رمز المقرر (حروف إنجليزية وأرقام)", "Course code (letters and digits)"}},
        {"title_ar", {"عنوان المقرر بالعربية", "Course title (Arabic)"}},
        {"title_en", {"عنوان المقرر بالإنجليزية", "Course title (English)"}},
        {"description", {"الوصف", "Description"}},
        {"create", {"إنشاء", "Create"}},
        {"enroll", {"سجّل في المقرر", "Enroll"}},
        {"enrolled", {"مسجّل", "Enrolled"}},
        {"open", {"فتح", "Open"}},
        {"no_items", {"لا يوجد شيء هنا بعد", "Nothing here yet"}},
        {"instructor", {"المدرس", "Instructor"}},
        {"assessments", {"الاختبارات", "Assessments"}},
        {"new_assessment", {"إنشاء اختبار جديد", "Create a new assessment"}},
        {"title", {"العنوان", "Title"}},
        {"duration_min", {"المدة بالدقائق (اختياري)", "Duration in minutes (optional)"}},
        {"minutes", {"دقيقة", "min"}},
        {"threshold", {"حد الثقة للمراجعة البشرية (0.5 - 1)", "Confidence threshold for human review (0.5 - 1)"}},
        {"published", {"منشور", "Published"}},
        {"draft", {"مسودة", "Draft"}},
        {"publish", {"نشر للطلاب", "Publish to students"}},
        {"unpublish", {"إلغاء النشر", "Unpublish"}},
        {"questions", {"الأسئلة", "Questions"}},
        {"question_count", {"عدد الأسئلة", "Questions"}},
        {"add_question", {"إضافة سؤال", "Add a question"}},
        {"q_type", {"نوع السؤال", "Question type"}},
        {"q_body", {"نص السؤال", "Question text"}},
        {"q_options", {"الخيارات (خيار في كل سطر، من 2 إلى 8)", "Options (one per line, 2 to 8)"}},
        {"q_correct", {"الإجابة الصحيحة", "Correct answer"}},
        {"q_correct_hint", {"اختيار متعدد: رقم الخيار الصحيح. صح/خطأ: true أو false. قصير: الإجابات المقبولة مفصولة بـ | . مقالي: إجابة نموذجية اختيارية", "Multiple choice: number of the correct option. True/False: true or false. Short: accepted answers separated by | . Essay: optional model answer"}},
        {"q_rubric", {"معايير التصحيح (للمقالي)", "Grading rubric (essays)"}},
        {"q_max", {"الدرجة", "Points"}},
        {"points", {"درجة", "pts"}},
        {"type_mcq", {"اختيار متعدد", "Multiple choice"}},
        {"type_true_false", {"صح / خطأ", "True / False"}},
        {"type_short", {"إجابة قصيرة", "Short answer"}},
        {"type_essay", {"مقالي", "Essay"}},
        {"true", {"صح", "True"}},
        {"false", {"خطأ", "False"}},
        {"manage", {"إدارة", "Manage"}},
        {"take", {"ابدأ الاختبار", "Start"}},
        {"view_result", {"عرض النتيجة", "View result"}},
        {"submit_answers", {"تسليم الإجابات", "Submit answers"}},
        {"results", {"النتائج", "Results"}},
        {"student_name", {"الطالب", "Student"}},
        {"score", {"الدرجة", "Score"}},
        {"status", {"الحالة", "Status"}},
        {"st_submitted", {"بانتظار المراجعة", "Awaiting review"}},
        {"st_graded", {"تم التصحيح", "Graded"}},
        {"pending", {"بانتظار المراجعة", "Pending review"}},
        {"pending_count", {"أسئلة بانتظار المراجعة", "questions pending review"}},
        {"your_answer", {"إجابتك", "Your answer"}},
        {"no_answer", {"(بدون إجابة)", "(no answer)"}},
        {"total", {"المجموع", "Total"}},
        {"correct_is", {"الإجابة الصحيحة", "Correct answer"}},
        {"back_course", {"العودة إلى المقرر", "Back to course"}},
        {"back_assess", {"العودة إلى الاختبار", "Back to assessment"}},
        {"has_submissions", {"تم تسليم هذا الاختبار من طلاب", "Students have submitted this assessment"}},
        {"submissions", {"تسليمات الطلاب", "Student submissions"}},
        {"open_note", {"الوقت المحدد للاختبار للإرشاد فقط في هذه النسخة", "The duration is advisory in this version"}},
        {"msg_created", {"تم الإنشاء", "Created"}},
        {"msg_enrolled", {"تم تسجيلك في المقرر", "You are enrolled"}},
        {"msg_saved", {"تم الحفظ", "Saved"}},
        {"msg_published", {"تم النشر", "Published"}},
        {"msg_unpublished", {"تم إلغاء النشر", "Unpublished"}},
        {"msg_exists", {"هذا الرمز مستخدم من قبل", "That code is already used"}},
        {"msg_need_question", {"أضف سؤالًا واحدًا على الأقل قبل النشر", "Add at least one question before publishing"}},
        {"msg_locked", {"لا يمكن التعديل: الاختبار منشور أو توجد تسليمات", "Cannot change: the assessment is published or has submissions"}},
        {"msg_enroll_first", {"سجّل في المقرر أولًا", "Please enroll in the course first"}},
        {"msg_reviewed", {"تم حفظ المراجعة", "Review saved"}},
        {"msg_dispute_sent", {"تم إرسال طلب المراجعة إلى المدرس", "Your review request was sent to the teacher"}},
        {"msg_cannot_dispute", {"لا يمكن الاعتراض على هذه الدرجة (تم الاعتراض عليها من قبل أو غير متاحة)", "This grade cannot be disputed (already disputed or not available)"}},
        {"queue_empty", {"لا توجد إجابات بانتظار المراجعة", "No answers are waiting for review"}},
        {"course", {"المقرر", "Course"}},
        {"assessment", {"الاختبار", "Assessment"}},
        {"question", {"السؤال", "Question"}},
        {"review", {"مراجعة", "Review"}},
        {"st_needs_review", {"بانتظار المراجعة", "Needs review"}},
        {"st_in_review", {"قيد المراجعة", "In review"}},
        {"st_disputed", {"اعتراض طالب", "Student dispute"}},
        {"student_answer", {"إجابة الطالب", "Student answer"}},
        {"model_answer", {"الإجابة النموذجية / الصحيحة", "Model / correct answer"}},
        {"rubric", {"معايير التصحيح", "Grading rubric"}},
        {"auto_suggestion", {"الدرجة الآلية المبدئية", "Provisional automatic score"}},
        {"confidence", {"الثقة", "Confidence"}},
        {"ai_feedback", {"ملاحظات الذكاء الاصطناعي", "AI feedback"}},
        {"dispute_reason", {"سبب اعتراض الطالب", "Student's reason for the dispute"}},
        {"prev_review", {"المراجعة السابقة", "Previous review"}},
        {"final_score", {"الدرجة النهائية", "Final score"}},
        {"notes", {"ملاحظات للطالب (اختياري)", "Notes for the student (optional)"}},
        {"save_review", {"حفظ المراجعة", "Save review"}},
        {"already_reviewed", {"تمت مراجعة هذه الإجابة", "This answer has already been reviewed"}},
        {"back_queue", {"العودة إلى الطابور", "Back to the queue"}},
        {"dispute_btn", {"طلب مراجعة هذه الدرجة", "Request a review of this grade"}},
        {"dispute_why", {"لماذا تعتقد أن الدرجة غير صحيحة؟", "Why do you think the grade is wrong?"}},
        {"dispute_send", {"إرسال الطلب", "Send request"}},
        {"dispute_open", {"طلب المراجعة قيد النظر", "Review request pending"}},
        {"teacher_notes", {"ملاحظات المدرس", "Teacher notes"}},
        {"disputed_first", {"اعتراضات الطلاب تظهر أولًا", "Student disputes are listed first"}},
        {"spot_check", {"عينة للتدقيق: إجابات صحّحها الذكاء الاصطناعي تلقائيًا", "Spot check: answers graded automatically by AI"}},
        {"st_auto_graded", {"صُحّح بالذكاء الاصطناعي", "Graded by AI"}},
        {"you", {"أنت", "You"}},
        {"ai_name", {"المساعد", "Assistant"}},
        {"assistant_hint", {"اسأل عن شرح مفهوم أو خطة مذاكرة. قد يخطئ المساعد، فتحقق من المعلومات المهمة مع مدرسك.", "Ask for an explanation or a study plan. The assistant can make mistakes: verify important facts with your instructor."}},
        {"ask_placeholder", {"اكتب سؤالك هنا", "Type your question here"}},
        {"send", {"إرسال", "Send"}},
        {"new_chat", {"محادثة جديدة", "New chat"}},
        {"assistant_off", {"المساعد الذكي غير مفعّل: لم يُضبط مفتاح الذكاء الاصطناعي على الخادم", "The AI assistant is off: no AI key is configured on the server"}},
        {"chat_empty", {"ابدأ المحادثة بسؤالك الأول", "Start the conversation with your first question"}},
        {"rec_generate", {"اقتراح خطة مذاكرة", "Get study recommendations"}},
        {"rec_none", {"لا توجد توصيات بعد. افتح نتيجة اختبار واطلب توصيات منها", "No recommendations yet. Open an exam result and request some"}},
        {"rec_for", {"بخصوص", "About"}},
        {"msg_rate_limited", {"وصلت للحد الأقصى من الرسائل في الساعة، حاول لاحقًا", "You reached the hourly message limit, please try later"}},
        {"msg_ai_error", {"تعذّر الاتصال بالمساعد الآن، حاول مرة أخرى", "The assistant is unavailable right now, please try again"}},
        {"msg_empty", {"اكتب رسالة أولًا (حتى 2000 حرف)", "Please write a message first (up to 2000 characters)"}},
        {"msg_ai_off", {"المساعد الذكي غير مفعّل على الخادم", "The AI assistant is not enabled on the server"}},
        {"msg_rec_saved", {"تم إنشاء التوصيات", "Recommendations created"}},
        {"msg_no_weak", {"أحسنت! لا توجد نقاط ضعف واضحة في هذا الاختبار", "Well done! No clear weak points in this assessment"}},
    };
    auto it = D.find(key);
    if (it == D.end()) return tr(lang, key);
    return lang == "en" ? it->second.second : it->second.first;
}

inline std::string msgBox(const std::string &lang, const std::string &code) {
    if (code.empty()) return "";
    static const char *okCodes[] = {"created", "enrolled", "saved", "published", "unpublished", "reviewed", "dispute_sent", "rec_saved"};
    bool ok = false;
    for (const char *c : okCodes)
        if (code == c) ok = true;
    const std::string key = "msg_" + code;
    std::string text = tr3(lang, key);
    if (text == key) {  // unknown code from the URL: never echo it
        text = tr3(lang, "msg_invalid");
        ok = false;
    }
    return std::string("<div class=\"alert ") + (ok ? "ok" : "err") + "\">" + text + "</div>";
}

inline std::string csrfField(const PageCtx &c) {
    return "<input type=\"hidden\" name=\"csrf\" value=\"" + esc(c.csrf) + "\">";
}
inline std::string lab(const std::string &text, const std::string &input) {
    return "<label>" + text + input + "</label>";
}
inline const std::string &courseTitle(const PageCtx &c, const CourseRow &r) {
    return c.lang == "en" ? r.titleEn : r.titleAr;
}
inline int toIndex(const std::string &s) {
    if (s.empty() || s.size() > 3) return -1;
    for (unsigned char ch : s)
        if (!std::isdigit(ch)) return -1;
    return std::stoi(s);
}
inline std::string typeLabel(const PageCtx &c, const std::string &t) { return tr3(c.lang, "type_" + t); }

inline std::string answerDisplay(const PageCtx &c, const QuestionRow &q, const std::string &ans) {
    if (ans.empty()) return tr3(c.lang, "no_answer");
    if (q.type == "mcq") {
        int i = toIndex(ans);
        if (i >= 0 && static_cast<size_t>(i) < q.options.size()) return esc(q.options[i]);
        return esc(ans);
    }
    if (q.type == "true_false") return ans == "true" ? tr3(c.lang, "true") : tr3(c.lang, "false");
    return esc(ans);
}

inline std::string correctDisplay(const PageCtx &c, const QuestionRow &q) {
    if (q.type == "mcq") {
        int i = toIndex(q.correct);
        if (i >= 0 && static_cast<size_t>(i) < q.options.size()) return esc(q.options[i]);
        return "";
    }
    if (q.type == "true_false") return q.correct == "true" ? tr3(c.lang, "true") : tr3(c.lang, "false");
    return esc(q.correct);
}

// ---------------- Courses list ----------------
inline std::string coursesPage(const PageCtx &c, bool isStudent, bool canCreate,
                               const std::vector<CourseRow> &rows, const std::string &msg) {
    std::string b = "<main class=\"wrap\"><h1>" + tr3(c.lang, "courses") + "</h1>" + msgBox(c.lang, msg);
    if (canCreate) {
        b += "<details class=\"panel\"><summary>" + tr3(c.lang, "new_course") + "</summary>";
        b += "<form method=\"post\" action=\"/courses/new\" class=\"stack\">" + csrfField(c);
        b += lab(tr3(c.lang, "course_code"), "<input name=\"code\" required minlength=\"2\" maxlength=\"20\" pattern=\"[A-Za-z0-9-]{2,20}\">");
        b += lab(tr3(c.lang, "title_ar"), "<input name=\"title_ar\" required maxlength=\"120\">");
        b += lab(tr3(c.lang, "title_en"), "<input name=\"title_en\" required maxlength=\"120\">");
        b += lab(tr3(c.lang, "description"), "<textarea name=\"description\" maxlength=\"1000\" rows=\"3\"></textarea>");
        b += "<button class=\"btn\" type=\"submit\">" + tr3(c.lang, "create") + "</button></form></details>";
    }
    if (rows.empty()) b += "<p class=\"muted\">" + tr3(c.lang, "no_items") + "</p>";
    b += "<div class=\"cards left\">";
    for (const auto &r : rows) {
        b += "<div class=\"card course\"><h3>" + esc(courseTitle(c, r)) + "</h3><p class=\"muted\">" + esc(r.code) + " · " +
             tr3(c.lang, "instructor") + ": " + esc(r.teacher) + "</p>";
        b += "<a class=\"btn small\" href=\"/course?id=" + std::to_string(r.id) + "\">" + tr3(c.lang, "open") + "</a> ";
        if (isStudent && !r.enrolled) {
            b += "<form class=\"inline\" method=\"post\" action=\"/courses/enroll\">" + csrfField(c) +
                 "<input type=\"hidden\" name=\"course_id\" value=\"" + std::to_string(r.id) +
                 "\"><button class=\"btn small ghost\" type=\"submit\">" + tr3(c.lang, "enroll") + "</button></form>";
        } else if (isStudent) {
            b += "<span class=\"badge ok\">" + tr3(c.lang, "enrolled") + "</span>";
        }
        b += "</div>";
    }
    b += "</div></main>";
    return layout(c, tr3(c.lang, "courses"), b);
}

// ---------------- One course ----------------
inline std::string coursePage(const PageCtx &c, const CourseRow &course, const std::vector<AssessRow> &as,
                              bool isManager, bool isStudent, bool enrolled, const std::string &msg) {
    const std::string cid = std::to_string(course.id);
    std::string b = "<main class=\"wrap\"><h1>" + esc(courseTitle(c, course)) + "</h1>" + msgBox(c.lang, msg);
    b += "<p class=\"muted\">" + esc(course.code) + " · " + tr3(c.lang, "instructor") + ": " + esc(course.teacher) + "</p>";
    if (!course.description.empty()) b += "<p>" + esc(course.description) + "</p>";
    if (isStudent && !enrolled) {
        b += "<form method=\"post\" action=\"/courses/enroll\">" + csrfField(c) + "<input type=\"hidden\" name=\"course_id\" value=\"" + cid +
             "\"><button class=\"btn\" type=\"submit\">" + tr3(c.lang, "enroll") + "</button></form></main>";
        return layout(c, courseTitle(c, course), b);
    }
    if (isManager) {
        b += "<details class=\"panel\"><summary>" + tr3(c.lang, "new_assessment") + "</summary>";
        b += "<form method=\"post\" action=\"/assessments/new\" class=\"stack\">" + csrfField(c) +
             "<input type=\"hidden\" name=\"course_id\" value=\"" + cid + "\">";
        b += lab(tr3(c.lang, "title"), "<input name=\"title\" required maxlength=\"200\">");
        b += lab(tr3(c.lang, "duration_min"), "<input name=\"duration\" type=\"number\" min=\"1\" max=\"600\">");
        b += lab(tr3(c.lang, "threshold"), "<input name=\"threshold\" type=\"number\" step=\"0.01\" min=\"0.5\" max=\"1\" value=\"0.75\">");
        b += "<button class=\"btn\" type=\"submit\">" + tr3(c.lang, "create") + "</button></form></details>";
    }
    b += "<h2>" + tr3(c.lang, "assessments") + "</h2>";
    if (as.empty()) b += "<p class=\"muted\">" + tr3(c.lang, "no_items") + "</p>";
    else {
        b += "<div class=\"scroll\"><table><thead><tr><th>" + tr3(c.lang, "title") + "</th><th>" + tr3(c.lang, "question_count") +
             "</th><th>" + tr3(c.lang, "minutes") + "</th><th>" + tr3(c.lang, "status") + "</th><th></th></tr></thead><tbody>";
        for (const auto &a : as) {
            const std::string aid = std::to_string(a.id);
            b += "<tr><td>" + esc(a.title) + "</td><td>" + std::to_string(a.nq) + "</td><td>" +
                 (a.duration > 0 ? std::to_string(a.duration) : "-") + "</td><td>";
            if (isManager) b += std::string("<span class=\"badge ") + (a.published ? "ok" : "") + "\">" + tr3(c.lang, a.published ? "published" : "draft") + "</span>";
            else if (a.submitted) b += "<span class=\"badge ok\">" + tr3(c.lang, "st_graded") + "</span>";
            b += "</td><td>";
            if (isManager) {
                b += "<a class=\"btn small\" href=\"/assessment/manage?id=" + aid + "\">" + tr3(c.lang, "manage") + "</a> ";
                b += "<a class=\"btn small ghost\" href=\"/assessment/submissions?id=" + aid + "\">" + tr3(c.lang, "results") + "</a>";
            } else if (a.submitted) {
                b += "<a class=\"btn small ghost\" href=\"/result?id=" + aid + "\">" + tr3(c.lang, "view_result") + "</a>";
            } else {
                b += "<a class=\"btn small\" href=\"/assessment?id=" + aid + "\">" + tr3(c.lang, "take") + "</a>";
            }
            b += "</td></tr>";
        }
        b += "</tbody></table></div>";
    }
    b += "<p><a href=\"/courses\">" + tr3(c.lang, "back") + "</a></p></main>";
    return layout(c, courseTitle(c, course), b);
}

// ---------------- Manage assessment (teacher) ----------------
inline std::string managePage(const PageCtx &c, long long aid, const std::string &title, long long courseId,
                              bool published, int duration, double thr, long long nsub,
                              const std::vector<QuestionRow> &qs, const std::string &msg) {
    const std::string id = std::to_string(aid);
    std::string b = "<main class=\"wrap\"><h1>" + esc(title) + "</h1>" + msgBox(c.lang, msg);
    b += "<p class=\"muted\"><span class=\"badge " + std::string(published ? "ok" : "") + "\">" + tr3(c.lang, published ? "published" : "draft") + "</span> · " +
         tr3(c.lang, "minutes") + ": " + (duration > 0 ? std::to_string(duration) : "-") + " · " + tr3(c.lang, "threshold") + ": " + fmtNum(thr) + "</p>";
    if (duration > 0) b += "<p class=\"muted\"><small>" + tr3(c.lang, "open_note") + "</small></p>";
    if (nsub > 0) b += "<div class=\"alert err\">" + tr3(c.lang, "has_submissions") + " (" + std::to_string(nsub) + ")</div>";
    b += "<form method=\"post\" action=\"/assessments/publish\" class=\"inline\">" + csrfField(c) + "<input type=\"hidden\" name=\"id\" value=\"" + id +
         "\"><input type=\"hidden\" name=\"publish\" value=\"" + (published ? "false" : "true") + "\"><button class=\"btn\" type=\"submit\">" +
         tr3(c.lang, published ? "unpublish" : "publish") + "</button></form> ";
    b += "<a class=\"btn ghost\" href=\"/assessment/submissions?id=" + id + "\">" + tr3(c.lang, "submissions") + "</a>";

    b += "<h2>" + tr3(c.lang, "questions") + " (" + std::to_string(qs.size()) + ")</h2>";
    if (qs.empty()) b += "<p class=\"muted\">" + tr3(c.lang, "no_items") + "</p>";
    int n = 0;
    for (const auto &q : qs) {
        b += "<div class=\"qcard\"><div class=\"qhead\"><strong>" + std::to_string(++n) + ".</strong> <span class=\"badge\">" + typeLabel(c, q.type) +
             "</span> <span class=\"badge\">" + fmtNum(q.maxScore) + " " + tr3(c.lang, "points") + "</span></div><p>" + esc(q.body) + "</p>";
        if (q.type == "mcq") {
            b += "<ol>";
            for (const auto &o : q.options) b += "<li>" + esc(o) + "</li>";
            b += "</ol>";
        }
        std::string cd = correctDisplay(c, q);
        if (!cd.empty()) b += "<p class=\"muted\">" + tr3(c.lang, "correct_is") + ": <strong>" + cd + "</strong></p>";
        b += "</div>";
    }
    if (!published) {
        b += "<details class=\"panel\" open><summary>" + tr3(c.lang, "add_question") + "</summary>";
        b += "<form method=\"post\" action=\"/questions/new\" class=\"stack\">" + csrfField(c) + "<input type=\"hidden\" name=\"assessment_id\" value=\"" + id + "\">";
        std::string sel = "<select name=\"type\">";
        for (const char *t : {"mcq", "true_false", "short", "essay"}) sel += std::string("<option value=\"") + t + "\">" + typeLabel(c, t) + "</option>";
        sel += "</select>";
        b += lab(tr3(c.lang, "q_type"), sel);
        b += lab(tr3(c.lang, "q_body"), "<textarea name=\"body\" required maxlength=\"2000\" rows=\"3\"></textarea>");
        b += lab(tr3(c.lang, "q_options"), "<textarea name=\"options\" rows=\"4\" maxlength=\"2000\"></textarea>");
        b += lab(tr3(c.lang, "q_correct") + "<small>" + tr3(c.lang, "q_correct_hint") + "</small>", "<input name=\"correct\" maxlength=\"500\">");
        b += lab(tr3(c.lang, "q_rubric"), "<textarea name=\"rubric\" rows=\"2\" maxlength=\"1000\"></textarea>");
        b += lab(tr3(c.lang, "q_max"), "<input name=\"max_score\" type=\"number\" step=\"0.5\" min=\"0.5\" max=\"100\" value=\"1\" required>");
        b += "<button class=\"btn\" type=\"submit\">" + tr3(c.lang, "add_question") + "</button></form></details>";
    }
    b += "<p><a href=\"/course?id=" + std::to_string(courseId) + "\">" + tr3(c.lang, "back_course") + "</a></p></main>";
    return layout(c, title, b);
}

// ---------------- Take assessment (student) ----------------
inline std::string takePage(const PageCtx &c, long long aid, const std::string &title, int duration,
                            const std::vector<QuestionRow> &qs) {
    const std::string id = std::to_string(aid);
    std::string b = "<main class=\"wrap\"><h1>" + esc(title) + "</h1>";
    if (duration > 0) b += "<p class=\"muted\">" + tr3(c.lang, "minutes") + ": " + std::to_string(duration) + "</p>";
    b += "<form method=\"post\" action=\"/assessment/submit\">" + csrfField(c) + "<input type=\"hidden\" name=\"id\" value=\"" + id + "\">";
    int n = 0;
    for (const auto &q : qs) {
        const std::string name = "q_" + std::to_string(q.id);
        b += "<div class=\"qcard\"><div class=\"qhead\"><strong>" + std::to_string(++n) + ".</strong> <span class=\"badge\">" + fmtNum(q.maxScore) + " " +
             tr3(c.lang, "points") + "</span></div><p>" + esc(q.body) + "</p>";
        if (q.type == "mcq") {
            for (size_t i = 0; i < q.options.size(); ++i)
                b += "<label class=\"opt\"><input type=\"radio\" name=\"" + name + "\" value=\"" + std::to_string(i) + "\"> " + esc(q.options[i]) + "</label>";
        } else if (q.type == "true_false") {
            b += "<label class=\"opt\"><input type=\"radio\" name=\"" + name + "\" value=\"true\"> " + tr3(c.lang, "true") + "</label>";
            b += "<label class=\"opt\"><input type=\"radio\" name=\"" + name + "\" value=\"false\"> " + tr3(c.lang, "false") + "</label>";
        } else if (q.type == "short") {
            b += "<input name=\"" + name + "\" maxlength=\"500\">";
        } else {
            b += "<textarea name=\"" + name + "\" rows=\"6\" maxlength=\"10000\"></textarea>";
        }
        b += "</div>";
    }
    b += "<button class=\"btn\" type=\"submit\">" + tr3(c.lang, "submit_answers") + "</button></form></main>";
    return layout(c, title, b);
}

// ---------------- Student result ----------------
inline std::string resultPage(const PageCtx &c, long long aid, const std::string &title,
                              const std::vector<ResultRow> &rows, const std::string &msg) {
    double earned = 0, total = 0;
    long long pending = 0;
    for (const auto &r : rows) {
        total += r.q.maxScore;
        if (r.hasScore) earned += r.score;
        else ++pending;
    }
    std::string b = "<main class=\"wrap\"><h1>" + esc(title) + "</h1>" + msgBox(c.lang, msg);
    b += "<div class=\"card big\">" + tr3(c.lang, "total") + ": <strong>" + fmtNum(earned) + " / " + fmtNum(total) + "</strong>";
    if (pending > 0) b += "<br><small class=\"muted\">" + std::to_string(pending) + " " + tr3(c.lang, "pending_count") + "</small>";
    b += "</div>";
    int n = 0;
    for (const auto &r : rows) {
        b += "<div class=\"qcard\"><div class=\"qhead\"><strong>" + std::to_string(++n) + ".</strong> <span class=\"badge\">" + typeLabel(c, r.q.type) + "</span> ";
        if (r.hasScore) b += "<span class=\"badge ok\">" + fmtNum(r.score) + " / " + fmtNum(r.q.maxScore) + "</span>";
        else b += "<span class=\"badge\">" + tr3(c.lang, "pending") + "</span>";
        if (r.status == "disputed") b += " <span class=\"badge\">" + tr3(c.lang, "dispute_open") + "</span>";
        if (r.status == "auto_graded") b += " <span class=\"badge\">" + tr3(c.lang, "st_auto_graded") + "</span>";
        b += "</div><p>" + esc(r.q.body) + "</p><p class=\"muted\">" + tr3(c.lang, "your_answer") + ": " + answerDisplay(c, r.q, r.answer) + "</p>";
        if (!r.notes.empty()) b += "<p class=\"note\"><strong>" + tr3(c.lang, "teacher_notes") + ":</strong> " + esc(r.notes) + "</p>";
        if (r.status == "auto_graded" && !r.aiFeedback.empty())
            b += "<p class=\"muted\">" + tr3(c.lang, "ai_feedback") + ": " + esc(r.aiFeedback) + "</p>";
        if (r.gradeId > 0 && (r.status == "final" || r.status == "auto_graded") && !r.wasDisputed) {
            b += "<details class=\"dispute\"><summary>" + tr3(c.lang, "dispute_btn") + "</summary>";
            b += "<form method=\"post\" action=\"/grades/dispute\" class=\"stack\">" + csrfField(c) +
                 "<input type=\"hidden\" name=\"grade_id\" value=\"" + std::to_string(r.gradeId) + "\">" +
                 "<input type=\"hidden\" name=\"assessment_id\" value=\"" + std::to_string(aid) + "\">";
            b += lab(tr3(c.lang, "dispute_why"), "<textarea name=\"reason\" required maxlength=\"500\" rows=\"3\"></textarea>");
            b += "<button class=\"btn small\" type=\"submit\">" + tr3(c.lang, "dispute_send") + "</button></form></details>";
        }
        b += "</div>";
    }
    b += "<form class=\"inline\" method=\"post\" action=\"/recommendations/generate\">" + csrfField(c) + "<input type=\"hidden\" name=\"assessment_id\" value=\"" +
         std::to_string(aid) + "\"><button class=\"btn\" type=\"submit\">" + tr3(c.lang, "rec_generate") + "</button></form> ";
    b += "<a class=\"btn ghost\" href=\"/recommendations\">" + tr3(c.lang, "recommendations") + "</a>";
    b += "<p><a href=\"/courses\">" + tr3(c.lang, "back") + "</a></p></main>";
    return layout(c, title, b);
}

// ---------------- Teacher: submissions of one assessment ----------------
inline std::string submissionsPage(const PageCtx &c, long long aid, const std::string &title,
                                   const std::vector<SubRow> &rows, double maxScore) {
    std::string b = "<main class=\"wrap\"><h1>" + esc(title) + "</h1><h2>" + tr3(c.lang, "submissions") + "</h2>";
    if (rows.empty()) b += "<p class=\"muted\">" + tr3(c.lang, "no_items") + "</p>";
    else {
        b += "<div class=\"scroll\"><table><thead><tr><th>" + tr3(c.lang, "student_name") + "</th><th>" + tr3(c.lang, "email") + "</th><th>" +
             tr3(c.lang, "score") + "</th><th>" + tr3(c.lang, "status") + "</th></tr></thead><tbody>";
        for (const auto &r : rows) {
            b += "<tr><td>" + esc(r.name) + "</td><td>" + esc(r.email) + "</td><td>" + fmtNum(r.score) + " / " + fmtNum(maxScore) + "</td><td>";
            b += r.pending > 0 ? tr3(c.lang, "st_submitted") + " (" + std::to_string(r.pending) + ")" : tr3(c.lang, "st_graded");
            b += "</td></tr>";
        }
        b += "</tbody></table></div>";
    }
    b += "<p><a href=\"/assessment/manage?id=" + std::to_string(aid) + "\">" + tr3(c.lang, "back_assess") + "</a></p></main>";
    return layout(c, title, b);
}

// ---------------- Review queue (teacher/admin) ----------------
inline std::string shorten(const std::string &s, size_t n) {
    if (s.size() <= n) return s;
    size_t k = n;
    while (k > 0 && (static_cast<unsigned char>(s[k]) & 0xC0) == 0x80) --k;  // do not cut a UTF-8 character
    return s.substr(0, k) + "…";
}

inline std::string statusLabel(const PageCtx &c, const std::string &st) { return tr3(c.lang, "st_" + st); }

inline std::string queueTable(const PageCtx &c, const std::vector<QueueRow> &rows) {
    std::string b = "<div class=\"scroll\"><table><thead><tr><th>" + tr3(c.lang, "student_name") + "</th><th>" + tr3(c.lang, "course") + "</th><th>" +
                    tr3(c.lang, "assessment") + "</th><th>" + tr3(c.lang, "question") + "</th><th>" + tr3(c.lang, "status") + "</th><th></th></tr></thead><tbody>";
    for (const auto &r : rows) {
        b += "<tr><td>" + esc(r.student) + "</td><td>" + esc(r.course) + "</td><td>" + esc(r.assessment) + "</td><td>" + typeLabel(c, r.type) + ": " +
             esc(shorten(r.body, 80)) + "</td><td>" + statusLabel(c, r.status) + "</td><td><a class=\"btn small\" href=\"/review?id=" + std::to_string(r.gradeId) +
             "\">" + tr3(c.lang, "review") + "</a></td></tr>";
    }
    return b + "</tbody></table></div>";
}

inline std::string queuePage(const PageCtx &c, const std::vector<QueueRow> &rows, const std::vector<QueueRow> &spot, const std::string &msg) {
    std::string b = "<main class=\"wrap\"><h1>" + tr3(c.lang, "review_queue") + "</h1>" + msgBox(c.lang, msg);
    if (rows.empty()) b += "<p class=\"muted\">" + tr3(c.lang, "queue_empty") + "</p>";
    else b += "<p class=\"muted\"><small>" + tr3(c.lang, "disputed_first") + "</small></p>" + queueTable(c, rows);
    if (!spot.empty()) b += "<h2>" + tr3(c.lang, "spot_check") + "</h2>" + queueTable(c, spot);
    b += "</main>";
    return layout(c, tr3(c.lang, "review_queue"), b);
}

inline std::string reviewPage(const PageCtx &c, const ReviewDetail &d, bool canReview, const std::string &msg) {
    const std::string gid = std::to_string(d.gradeId);
    std::string b = "<main class=\"wrap\"><h1>" + tr3(c.lang, "review") + "</h1>" + msgBox(c.lang, msg);
    b += "<p class=\"muted\">" + tr3(c.lang, "student_name") + ": <strong>" + esc(d.student) + "</strong> · " + tr3(c.lang, "assessment") + ": " +
         esc(d.assessTitle) + " · <span class=\"badge\">" + statusLabel(c, d.status) + "</span></p>";
    b += "<div class=\"qcard\"><div class=\"qhead\"><span class=\"badge\">" + typeLabel(c, d.q.type) + "</span> <span class=\"badge\">" +
         fmtNum(d.q.maxScore) + " " + tr3(c.lang, "points") + "</span></div><p>" + esc(d.q.body) + "</p></div>";
    b += "<div class=\"qcard\"><strong>" + tr3(c.lang, "student_answer") + "</strong><p class=\"answer\">" + answerDisplay(c, d.q, d.answer) + "</p></div>";
    std::string cd = correctDisplay(c, d.q);
    if (!cd.empty()) b += "<p class=\"muted\">" + tr3(c.lang, "model_answer") + ": <strong>" + cd + "</strong></p>";
    if (!d.q.rubric.empty()) b += "<p class=\"muted\">" + tr3(c.lang, "rubric") + ": " + esc(d.q.rubric) + "</p>";
    if (d.hasAuto) b += "<p class=\"muted\">" + tr3(c.lang, "auto_suggestion") + ": " + fmtNum(d.autoScore) + (d.hasConf ? " (" + tr3(c.lang, "confidence") + " " + fmtNum(d.conf) + ")" : "") + "</p>";
    if (!d.aiFeedback.empty()) b += "<p class=\"muted\">" + tr3(c.lang, "ai_feedback") + ": " + esc(d.aiFeedback) + "</p>";
    if (!d.disputeReason.empty()) b += "<div class=\"alert err\"><strong>" + tr3(c.lang, "dispute_reason") + ":</strong> " + esc(d.disputeReason) + "</div>";
    if (d.hasPrev) b += "<p class=\"muted\">" + tr3(c.lang, "prev_review") + ": " + fmtNum(d.prevScore) + (d.prevNotes.empty() ? "" : " — " + esc(d.prevNotes)) + "</p>";
    if (canReview) {
        const double def = d.hasAuto ? d.autoScore : 0;
        b += "<form method=\"post\" action=\"/review/submit\" class=\"stack panel\">" + csrfField(c) + "<input type=\"hidden\" name=\"grade_id\" value=\"" + gid + "\">";
        b += lab(tr3(c.lang, "final_score") + " (0 - " + fmtNum(d.q.maxScore) + ")",
                 "<input name=\"final_score\" type=\"number\" step=\"0.25\" min=\"0\" max=\"" + fmtNum(d.q.maxScore) + "\" value=\"" + fmtNum(def) + "\" required>");
        b += lab(tr3(c.lang, "notes"), "<textarea name=\"notes\" rows=\"3\" maxlength=\"1000\"></textarea>");
        b += "<button class=\"btn\" type=\"submit\">" + tr3(c.lang, "save_review") + "</button></form>";
    } else {
        b += "<div class=\"alert ok\">" + tr3(c.lang, "already_reviewed") + "</div>";
    }
    b += "<p><a href=\"/reviews\">" + tr3(c.lang, "back_queue") + "</a> · <a href=\"/assessment/submissions?id=" + std::to_string(d.assessId) + "\">" +
         tr3(c.lang, "submissions") + "</a></p></main>";
    return layout(c, tr3(c.lang, "review"), b);
}

// ---------------- AI assistant ----------------
inline std::string assistantPage(const PageCtx &c, const std::vector<ChatRow> &rows, bool aiEnabled, const std::string &msg) {
    std::string b = "<main class=\"wrap\"><h1>" + tr3(c.lang, "assistant") + "</h1><p class=\"muted\">" + tr3(c.lang, "assistant_hint") + "</p>" + msgBox(c.lang, msg);
    if (!aiEnabled) b += "<div class=\"alert err\">" + tr3(c.lang, "assistant_off") + "</div>";
    b += "<div class=\"chat\">";
    if (rows.empty()) b += "<p class=\"muted\">" + tr3(c.lang, "chat_empty") + "</p>";
    for (const auto &r : rows) {
        const bool user = (r.sender == "user");
        b += std::string("<div class=\"msg ") + (user ? "user" : "bot") + "\"><div class=\"who\">" + tr3(c.lang, user ? "you" : "ai_name") +
             "</div><div class=\"bubble\">" + esc(r.content) + "</div></div>";
    }
    b += "</div><form method=\"post\" action=\"/assistant/ask\" class=\"stack\">" + csrfField(c) +
         "<textarea name=\"message\" required maxlength=\"2000\" rows=\"3\" placeholder=\"" + tr3(c.lang, "ask_placeholder") + "\"></textarea>" +
         "<button class=\"btn\" type=\"submit\">" + tr3(c.lang, "send") + "</button></form>";
    b += "<form class=\"inline\" method=\"post\" action=\"/assistant/new\">" + csrfField(c) + "<button class=\"btn ghost small\" type=\"submit\">" + tr3(c.lang, "new_chat") + "</button></form></main>";
    return layout(c, tr3(c.lang, "assistant"), b);
}

// ---------------- Recommendations ----------------
inline std::string recommendationsPage(const PageCtx &c, const std::vector<RecRow> &rows, const std::string &msg) {
    std::string b = "<main class=\"wrap\"><h1>" + tr3(c.lang, "recommendations") + "</h1>" + msgBox(c.lang, msg);
    if (rows.empty()) b += "<p class=\"muted\">" + tr3(c.lang, "rec_none") + "</p>";
    for (const auto &r : rows) {
        b += "<div class=\"qcard\"><p>" + esc(r.content) + "</p><p class=\"muted\"><small>";
        if (!r.assessment.empty()) b += tr3(c.lang, "rec_for") + ": " + esc(r.assessment) + " · ";
        b += esc(r.day);
        if (!r.reason.empty()) b += " · " + esc(r.reason);
        b += "</small></p></div>";
    }
    b += "<p><a href=\"/courses\">" + tr3(c.lang, "back") + "</a></p></main>";
    return layout(c, tr3(c.lang, "recommendations"), b);
}

}  // namespace eq
