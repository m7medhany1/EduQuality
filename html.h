// Bilingual (ar/en) text and HTML page builders. No Drogon dependency.
#pragma once
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace eq {

struct PageCtx {
    std::string lang = "ar";
    std::string path = "/";
    bool loggedIn = false;
    std::string role;
    std::string csrf;
};

struct UserRow {
    long long id = 0;
    std::string name, email, role;
};

inline std::string esc(const std::string &s) {
    std::string o;
    o.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '&': o += "&amp;"; break;
            case '<': o += "&lt;"; break;
            case '>': o += "&gt;"; break;
            case '"': o += "&quot;"; break;
            case '\'': o += "&#39;"; break;
            default: o += c;
        }
    }
    return o;
}

inline std::string tr(const std::string &lang, const std::string &key) {
    static const std::unordered_map<std::string, std::pair<std::string, std::string>> D = {
        {"tagline", {"منصة تقييم وضمان جودة التعليم بالذكاء الاصطناعي", "AI-powered assessment and education quality platform"}},
        {"student", {"الطالب", "Student"}},
        {"teacher", {"المدرس", "Teacher"}},
        {"admin", {"المدير", "Administrator"}},
        {"login", {"تسجيل الدخول", "Sign in"}},
        {"register", {"إنشاء حساب", "Create account"}},
        {"logout", {"تسجيل الخروج", "Sign out"}},
        {"dashboard", {"لوحة التحكم", "Dashboard"}},
        {"status", {"حالة النظام", "System status"}},
        {"email", {"البريد الإلكتروني", "Email"}},
        {"password", {"كلمة المرور", "Password"}},
        {"password_hint", {"٨ أحرف على الأقل", "At least 8 characters"}},
        {"full_name", {"الاسم الكامل", "Full name"}},
        {"no_account", {"ليس لديك حساب؟", "Don't have an account?"}},
        {"have_account", {"لديك حساب بالفعل؟", "Already have an account?"}},
        {"err_login", {"البريد الإلكتروني أو كلمة المرور غير صحيحة", "Incorrect email or password"}},
        {"err_exists", {"هذا البريد مسجّل مسبقًا", "This email is already registered"}},
        {"err_invalid", {"تحقق من البيانات المدخلة: الاسم والبريد وكلمة مرور من ٨ أحرف على الأقل", "Please check your input: name, email and a password of at least 8 characters"}},
        {"err_server", {"حدث خطأ غير متوقع، حاول لاحقًا", "Something went wrong, please try again"}},
        {"welcome", {"مرحبًا", "Welcome"}},
        {"your_role", {"صلاحيتك", "Your role"}},
        {"soon", {"قريبًا في المرحلة القادمة", "Coming in the next phase"}},
        {"student_desc", {"اختباراتي ونتائجي وتوصياتي", "My exams, results and recommendations"}},
        {"teacher_desc", {"مقرراتي وطابور المراجعة", "My courses and review queue"}},
        {"admin_desc", {"المستخدمون ومؤشرات الجودة", "Users and quality metrics"}},
        {"manage_users", {"إدارة المستخدمين", "Manage users"}},
        {"users", {"المستخدمون", "Users"}},
        {"name", {"الاسم", "Name"}},
        {"role", {"الدور", "Role"}},
        {"save", {"حفظ", "Save"}},
        {"msg_ok", {"تم الحفظ", "Saved"}},
        {"msg_self", {"لا يمكنك تغيير دورك بنفسك", "You cannot change your own role"}},
        {"msg_invalid", {"طلب غير صالح", "Invalid request"}},
        {"forbidden", {"ليس لديك صلاحية للوصول إلى هذه الصفحة", "You do not have permission to view this page"}},
        {"back", {"رجوع", "Back"}},
        {"courses", {"المقررات", "Courses"}},
        {"review_queue", {"طابور المراجعة", "Review queue"}},
        {"assistant", {"المساعد الذكي", "AI assistant"}},
        {"recommendations", {"توصياتي", "My recommendations"}},
    };
    auto it = D.find(key);
    if (it == D.end()) return key;
    return lang == "en" ? it->second.second : it->second.first;
}

inline std::string layout(const PageCtx &c, const std::string &title, const std::string &body) {
    const bool ar = (c.lang != "en");
    const std::string lang = ar ? "ar" : "en";
    const std::string other = ar ? "en" : "ar";
    std::string h;
    h += "<!doctype html><html lang=\"" + lang + "\" dir=\"" + (ar ? "rtl" : "ltr") + "\"><head>";
    h += "<meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">";
    h += "<title>" + esc(title) + " | EduQuality</title><link rel=\"stylesheet\" href=\"/css/style.css\"></head><body>";
    h += "<header class=\"nav\"><a class=\"brand\" href=\"/\">EduQuality</a><nav class=\"links\">";
    if (c.loggedIn) {
        h += "<a class=\"btn ghost\" href=\"/courses\">" + tr(lang, "courses") + "</a>";
        if (c.role == "teacher" || c.role == "admin") h += "<a class=\"btn ghost\" href=\"/reviews\">" + tr(lang, "review_queue") + "</a>";
        h += "<a class=\"btn ghost\" href=\"/assistant\">" + tr(lang, "assistant") + "</a>";
        h += "<a class=\"btn ghost\" href=\"/dashboard\">" + tr(lang, "dashboard") + "</a>";
        h += "<form class=\"inline\" method=\"post\" action=\"/logout\"><input type=\"hidden\" name=\"csrf\" value=\"" +
             esc(c.csrf) + "\"><button class=\"btn ghost\" type=\"submit\">" + tr(lang, "logout") + "</button></form>";
    } else {
        h += "<a class=\"btn ghost\" href=\"/login\">" + tr(lang, "login") + "</a>";
        h += "<a class=\"btn\" href=\"/register\">" + tr(lang, "register") + "</a>";
    }
    h += "<a class=\"btn ghost\" href=\"" + esc(c.path) + "?lang=" + other + "\">" + (ar ? "English" : "العربية") + "</a>";
    h += "</nav></header>" + body + "</body></html>";
    return h;
}

inline std::string alertBox(const std::string &lang, const std::string &code) {
    if (code.empty()) return "";
    std::string key = "err_server";
    if (code == "login") key = "err_login";
    else if (code == "exists") key = "err_exists";
    else if (code == "invalid") key = "err_invalid";
    return "<div class=\"alert err\">" + tr(lang, key) + "</div>";
}

inline std::string homePage(const PageCtx &c) {
    std::string b = "<main class=\"hero\"><h1>EduQuality</h1><p>" + tr(c.lang, "tagline") + "</p><div class=\"cards\">";
    b += "<div class=\"card\">🎓<h3>" + tr(c.lang, "student") + "</h3></div>";
    b += "<div class=\"card\">👩‍🏫<h3>" + tr(c.lang, "teacher") + "</h3></div>";
    b += "<div class=\"card\">📊<h3>" + tr(c.lang, "admin") + "</h3></div></div>";
    if (c.loggedIn) {
        b += "<a class=\"btn\" href=\"/dashboard\">" + tr(c.lang, "dashboard") + "</a> ";
    } else {
        b += "<a class=\"btn\" href=\"/login\">" + tr(c.lang, "login") + "</a> ";
    }
    b += "<a class=\"btn ghost\" href=\"/health\">" + tr(c.lang, "status") + "</a></main>";
    return layout(c, "EduQuality", b);
}

inline std::string loginPage(const PageCtx &c, const std::string &err) {
    std::string b = "<main class=\"auth\"><h1>" + tr(c.lang, "login") + "</h1>" + alertBox(c.lang, err);
    b += "<form method=\"post\" action=\"/login\">";
    b += "<label>" + tr(c.lang, "email") + "<input type=\"email\" name=\"email\" maxlength=\"254\" required autocomplete=\"username\"></label>";
    b += "<label>" + tr(c.lang, "password") + "<input type=\"password\" name=\"password\" maxlength=\"128\" required autocomplete=\"current-password\"></label>";
    b += "<button class=\"btn\" type=\"submit\">" + tr(c.lang, "login") + "</button></form>";
    b += "<p class=\"muted\">" + tr(c.lang, "no_account") + " <a href=\"/register\">" + tr(c.lang, "register") + "</a></p></main>";
    return layout(c, tr(c.lang, "login"), b);
}

inline std::string registerPage(const PageCtx &c, const std::string &err) {
    std::string b = "<main class=\"auth\"><h1>" + tr(c.lang, "register") + "</h1>" + alertBox(c.lang, err);
    b += "<form method=\"post\" action=\"/register\">";
    b += "<label>" + tr(c.lang, "full_name") + "<input type=\"text\" name=\"full_name\" maxlength=\"100\" required autocomplete=\"name\"></label>";
    b += "<label>" + tr(c.lang, "email") + "<input type=\"email\" name=\"email\" maxlength=\"254\" required autocomplete=\"username\"></label>";
    b += "<label>" + tr(c.lang, "password") + " <small>(" + tr(c.lang, "password_hint") + ")</small><input type=\"password\" name=\"password\" minlength=\"8\" maxlength=\"128\" required autocomplete=\"new-password\"></label>";
    b += "<button class=\"btn\" type=\"submit\">" + tr(c.lang, "register") + "</button></form>";
    b += "<p class=\"muted\">" + tr(c.lang, "have_account") + " <a href=\"/login\">" + tr(c.lang, "login") + "</a></p></main>";
    return layout(c, tr(c.lang, "register"), b);
}

inline std::string dashboardPage(const PageCtx &c, const std::string &name, const std::string &role) {
    std::string b = "<main class=\"wrap\"><h1>" + tr(c.lang, "welcome") + "، " + esc(name) + "</h1>";
    b += "<p class=\"muted\">" + tr(c.lang, "your_role") + ": <strong>" + tr(c.lang, role) + "</strong></p><div class=\"cards\">";
    if (role == "student") {
        b += "<a class=\"card link\" href=\"/courses\">📝<h3>" + tr(c.lang, "student_desc") + "</h3></a>";
        b += "<a class=\"card link\" href=\"/assistant\">🤖<h3>" + tr(c.lang, "assistant") + "</h3></a>";
        b += "<a class=\"card link\" href=\"/recommendations\">🎯<h3>" + tr(c.lang, "recommendations") + "</h3></a>";
    } else if (role == "teacher") {
        b += "<a class=\"card link\" href=\"/courses\">📚<h3>" + tr(c.lang, "teacher_desc") + "</h3></a>";
        b += "<a class=\"card link\" href=\"/reviews\">✅<h3>" + tr(c.lang, "review_queue") + "</h3></a>";
    } else if (role == "admin") {
        b += "<a class=\"card link\" href=\"/courses\">📚<h3>" + tr(c.lang, "courses") + "</h3></a>";
        b += "<a class=\"card link\" href=\"/reviews\">✅<h3>" + tr(c.lang, "review_queue") + "</h3></a>";
        b += "<a class=\"card link\" href=\"/admin/users\">👥<h3>" + tr(c.lang, "manage_users") + "</h3></a>";
        b += "<div class=\"card\">📊<h3>" + tr(c.lang, "admin_desc") + "</h3><small>" + tr(c.lang, "soon") + "</small></div>";
    }
    b += "</div></main>";
    return layout(c, tr(c.lang, "dashboard"), b);
}

inline std::string usersPage(const PageCtx &c, const std::vector<UserRow> &rows, const std::string &msg) {
    std::string b = "<main class=\"wrap\"><h1>" + tr(c.lang, "users") + "</h1>";
    if (msg == "ok") b += "<div class=\"alert ok\">" + tr(c.lang, "msg_ok") + "</div>";
    else if (msg == "self") b += "<div class=\"alert err\">" + tr(c.lang, "msg_self") + "</div>";
    else if (!msg.empty()) b += "<div class=\"alert err\">" + tr(c.lang, "msg_invalid") + "</div>";
    b += "<div class=\"scroll\"><table><thead><tr><th>#</th><th>" + tr(c.lang, "name") + "</th><th>" +
         tr(c.lang, "email") + "</th><th>" + tr(c.lang, "role") + "</th></tr></thead><tbody>";
    for (const auto &r : rows) {
        b += "<tr><td>" + std::to_string(r.id) + "</td><td>" + esc(r.name) + "</td><td>" + esc(r.email) + "</td><td>";
        b += "<form class=\"inline\" method=\"post\" action=\"/admin/users/role\">";
        b += "<input type=\"hidden\" name=\"csrf\" value=\"" + esc(c.csrf) + "\">";
        b += "<input type=\"hidden\" name=\"id\" value=\"" + std::to_string(r.id) + "\"><select name=\"role\">";
        for (const char *role : {"student", "teacher", "admin"}) {
            b += std::string("<option value=\"") + role + "\"" + (r.role == role ? " selected" : "") + ">" +
                 tr(c.lang, role) + "</option>";
        }
        b += "</select> <button class=\"btn small\" type=\"submit\">" + tr(c.lang, "save") + "</button></form></td></tr>";
    }
    b += "</tbody></table></div></main>";
    return layout(c, tr(c.lang, "users"), b);
}

inline std::string messagePage(const PageCtx &c, const std::string &key) {
    std::string b = "<main class=\"auth\"><div class=\"alert err\">" + tr(c.lang, key) + "</div>";
    b += "<a class=\"btn\" href=\"/\">" + tr(c.lang, "back") + "</a></main>";
    return layout(c, tr(c.lang, key), b);
}

}  // namespace eq
