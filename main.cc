// EduQuality - Phase 1: server skeleton, DB connection, health check, bilingual home page.
#include <drogon/drogon.h>

#include <cstdlib>
#include <string>

using namespace drogon;

static std::string env(const char *key, const char *fallback) {
    const char *v = std::getenv(key);
    return (v && *v) ? v : fallback;
}

// Language: ?lang=ar|en  ->  cookie "lang"  ->  default "ar"
static std::string detectLang(const HttpRequestPtr &req) {
    auto q = req->getParameter("lang");
    if (q == "ar" || q == "en") return q;
    auto c = req->getCookie("lang");
    if (c == "ar" || c == "en") return c;
    return "ar";
}

struct Texts {
    const char *title, *tagline, *student, *teacher, *admin, *login, *switchLang, *status;
};

static const Texts AR{"EduQuality",
                      "منصة تقييم وضمان جودة التعليم بالذكاء الاصطناعي",
                      "الطالب", "المدرس", "المدير", "تسجيل الدخول", "English", "حالة النظام"};
static const Texts EN{"EduQuality",
                      "AI-powered assessment and education quality platform",
                      "Student", "Teacher", "Admin", "Sign in", "العربية", "System status"};

static std::string renderHome(const std::string &lang) {
    const Texts &t = (lang == "ar") ? AR : EN;
    const std::string dir = (lang == "ar") ? "rtl" : "ltr";
    const std::string other = (lang == "ar") ? "en" : "ar";
    std::string h;
    h += "<!doctype html><html lang=\"" + lang + "\" dir=\"" + dir + "\"><head>";
    h += "<meta charset=\"utf-8\">";
    h += "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">";
    h += std::string("<title>") + t.title + "</title>";
    h += "<link rel=\"stylesheet\" href=\"/css/style.css\"></head><body>";
    h += "<header class=\"nav\"><div class=\"brand\">EduQuality</div>";
    h += "<a class=\"btn ghost\" href=\"/?lang=" + other + "\">" + t.switchLang + "</a></header>";
    h += "<main class=\"hero\">";
    h += std::string("<h1>") + t.title + "</h1><p>" + t.tagline + "</p>";
    h += "<div class=\"cards\">";
    h += std::string("<div class=\"card\">🎓<h3>") + t.student + "</h3></div>";
    h += std::string("<div class=\"card\">👩‍🏫<h3>") + t.teacher + "</h3></div>";
    h += std::string("<div class=\"card\">📊<h3>") + t.admin + "</h3></div>";
    h += "</div>";
    h += std::string("<a class=\"btn\" href=\"#\">") + t.login + "</a> ";
    h += std::string("<a class=\"btn ghost\" href=\"/health\">") + t.status + "</a>";
    h += "</main></body></html>";
    return h;
}

int main() {
    const std::string port = env("PORT", "8080");
    const std::string staticDir = env("STATIC_DIR", "./static");

    // PostgreSQL connection from environment variables
    app().createDbClient("postgresql",
                         env("DB_HOST", "localhost"),
                         static_cast<unsigned short>(std::stoi(env("DB_PORT", "5432"))),
                         env("DB_NAME", "eduquality"),
                         env("DB_USER", "eduquality"),
                         env("DB_PASSWORD", "eduquality"),
                         2);

    // Home page (ar/en)
    app().registerHandler(
        "/",
        [](const HttpRequestPtr &req, std::function<void(const HttpResponsePtr &)> &&cb) {
            auto lang = detectLang(req);
            auto resp = HttpResponse::newHttpResponse();
            resp->setContentTypeCode(CT_TEXT_HTML);
            resp->setBody(renderHome(lang));
            Cookie c("lang", lang);
            c.setPath("/");
            resp->addCookie(c);
            cb(resp);
        },
        {Get});

    // Health check (also verifies DB connectivity)
    app().registerHandler(
        "/health",
        [](const HttpRequestPtr &, std::function<void(const HttpResponsePtr &)> &&cb) {
            auto shared = std::make_shared<std::function<void(const HttpResponsePtr &)>>(std::move(cb));
            app().getDbClient()->execSqlAsync(
                "SELECT 1",
                [shared](const orm::Result &) {
                    Json::Value j;
                    j["status"] = "ok";
                    j["database"] = "up";
                    (*shared)(HttpResponse::newHttpJsonResponse(j));
                },
                [shared](const orm::DrogonDbException &e) {
                    Json::Value j;
                    j["status"] = "degraded";
                    j["database"] = "down";
                    j["error"] = e.base().what();
                    auto r = HttpResponse::newHttpJsonResponse(j);
                    r->setStatusCode(k503ServiceUnavailable);
                    (*shared)(r);
                });
        },
        {Get});

    app().setDocumentRoot(staticDir)
        .addListener("0.0.0.0", static_cast<uint16_t>(std::stoi(port)))
        .setThreadNum(2)
        .run();
    return 0;
}
