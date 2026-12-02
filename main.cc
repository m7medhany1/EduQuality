// EduQuality - Phase 2: authentication, sessions, CSRF protection and role-based access.
#include <drogon/drogon.h>

#include <cstdlib>
#include <string>

#include "html.h"
#include "security.h"

using namespace drogon;
using Cb = std::function<void(const HttpResponsePtr &)>;
using CbP = std::shared_ptr<Cb>;

static std::string env(const char *key, const char *fallback) {
    const char *v = std::getenv(key);
    return (v && *v) ? v : fallback;
}

// Language: ?lang=ar|en -> cookie "lang" -> default "ar"
static std::string detectLang(const HttpRequestPtr &req) {
    auto q = req->getParameter("lang");
    if (q == "ar" || q == "en") return q;
    auto c = req->getCookie("lang");
    if (c == "ar" || c == "en") return c;
    return "ar";
}

struct Auth {
    bool ok = false;
    int64_t id = 0;
    std::string role, name;
};

static Auth currentUser(const HttpRequestPtr &req) {
    Auth a;
    auto s = req->session();
    if (s && s->find("uid")) {
        a.ok = true;
        a.id = s->get<int64_t>("uid");
        a.role = s->get<std::string>("role");
        a.name = s->get<std::string>("name");
    }
    return a;
}

static std::string csrfToken(const SessionPtr &s) {
    if (!s) return "";
    if (!s->find("csrf")) s->insert("csrf", eq::randomToken());
    return s->get<std::string>("csrf");
}

static bool csrfOk(const HttpRequestPtr &req) {
    auto s = req->session();
    if (!s || !s->find("csrf")) return false;
    return eq::safeEqual(req->getParameter("csrf"), s->get<std::string>("csrf"));
}

static void startSession(const SessionPtr &s, int64_t id, const std::string &role, const std::string &name) {
    s->erase("csrf");  // fresh CSRF token after login
    s->insert("uid", id);
    s->insert("role", role);
    s->insert("name", name);
}

static eq::PageCtx makeCtx(const HttpRequestPtr &req, const std::string &lang, const Auth &u) {
    eq::PageCtx c;
    c.lang = lang;
    c.path = req->path();
    c.loggedIn = u.ok;
    c.csrf = u.ok ? csrfToken(req->session()) : "";
    return c;
}

static HttpResponsePtr htmlResp(const std::string &lang, const std::string &body) {
    auto r = HttpResponse::newHttpResponse();
    r->setContentTypeCode(CT_TEXT_HTML);
    r->setBody(body);
    Cookie c("lang", lang);
    c.setPath("/");
    r->addCookie(c);
    return r;
}

static HttpResponsePtr redirect(const std::string &url) {
    return HttpResponse::newRedirectionResponse(url);
}

static HttpResponsePtr forbidden(const HttpRequestPtr &req, const std::string &lang, const Auth &u) {
    auto r = htmlResp(lang, eq::messagePage(makeCtx(req, lang, u), "forbidden"));
    r->setStatusCode(k403Forbidden);
    return r;
}

int main() {
    const std::string port = env("PORT", "8080");
    const std::string staticDir = env("STATIC_DIR", "./static");

    app().createDbClient("postgresql", env("DB_HOST", "localhost"),
                         static_cast<unsigned short>(std::stoi(env("DB_PORT", "5432"))),
                         env("DB_NAME", "eduquality"), env("DB_USER", "eduquality"),
                         env("DB_PASSWORD", "eduquality"), 2);
    app().enableSession(7200);  // 2 hours

    // Optional first admin: set ADMIN_EMAIL and ADMIN_PASSWORD environment variables.
    app().registerBeginningAdvice([]() {
        const std::string ae = env("ADMIN_EMAIL", ""), ap = env("ADMIN_PASSWORD", "");
        if (ae.empty() || ap.empty()) return;
        std::string email = eq::normEmail(ae);
        std::string hash = eq::hashPassword(ap);
        app().getDbClient()->execSqlAsync(
            "INSERT INTO users (email, password_hash, full_name, role, lang) "
            "VALUES ($1, $2, 'Administrator', 'admin', 'ar') ON CONFLICT (email) DO NOTHING",
            [](const orm::Result &) { LOG_INFO << "Admin seed checked"; },
            [](const orm::DrogonDbException &e) { LOG_ERROR << "Admin seed failed: " << e.base().what(); },
            email, hash);
    });

    // ---------- Public pages ----------
    app().registerHandler(
        "/",
        [](const HttpRequestPtr &req, Cb &&cb) {
            auto lang = detectLang(req);
            auto u = currentUser(req);
            cb(htmlResp(lang, eq::homePage(makeCtx(req, lang, u))));
        },
        {Get});

    app().registerHandler(
        "/health",
        [](const HttpRequestPtr &, Cb &&cb) {
            auto shared = std::make_shared<Cb>(std::move(cb));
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

    // ---------- Login / Register / Logout ----------
    app().registerHandler(
        "/login",
        [](const HttpRequestPtr &req, Cb &&cb) {
            auto lang = detectLang(req);
            auto u = currentUser(req);
            if (u.ok) { cb(redirect("/dashboard")); return; }
            cb(htmlResp(lang, eq::loginPage(makeCtx(req, lang, u), req->getParameter("err"))));
        },
        {Get});

    app().registerHandler(
        "/login",
        [](const HttpRequestPtr &req, Cb &&cb) {
            auto shared = std::make_shared<Cb>(std::move(cb));
            std::string email = eq::normEmail(req->getParameter("email"));
            std::string pw = req->getParameter("password");
            auto session = req->session();
            if (email.empty() || pw.empty() || pw.size() > 128 || !session) {
                (*shared)(redirect("/login?err=login"));
                return;
            }
            app().getDbClient()->execSqlAsync(
                "SELECT id, password_hash, role, full_name FROM users WHERE email = $1 AND is_active",
                [shared, pw, session](const orm::Result &r) {
                    // Hash a dummy password when the user is unknown, to keep timing similar.
                    static const std::string dummy = eq::hashPassword("dummy-password");
                    if (r.empty()) {
                        eq::verifyPassword(pw, dummy);
                        (*shared)(redirect("/login?err=login"));
                        return;
                    }
                    if (!eq::verifyPassword(pw, r[0]["password_hash"].as<std::string>())) {
                        (*shared)(redirect("/login?err=login"));
                        return;
                    }
                    startSession(session, r[0]["id"].as<int64_t>(), r[0]["role"].as<std::string>(),
                                 r[0]["full_name"].as<std::string>());
                    (*shared)(redirect("/dashboard"));
                },
                [shared](const orm::DrogonDbException &e) {
                    LOG_ERROR << "login query failed: " << e.base().what();
                    (*shared)(redirect("/login?err=server"));
                },
                email);
        },
        {Post});

    app().registerHandler(
        "/register",
        [](const HttpRequestPtr &req, Cb &&cb) {
            auto lang = detectLang(req);
            auto u = currentUser(req);
            if (u.ok) { cb(redirect("/dashboard")); return; }
            cb(htmlResp(lang, eq::registerPage(makeCtx(req, lang, u), req->getParameter("err"))));
        },
        {Get});

    app().registerHandler(
        "/register",
        [](const HttpRequestPtr &req, Cb &&cb) {
            auto shared = std::make_shared<Cb>(std::move(cb));
            std::string name = eq::trim(req->getParameter("full_name"));
            std::string email = eq::normEmail(req->getParameter("email"));
            std::string pw = req->getParameter("password");
            std::string lang = detectLang(req);
            auto session = req->session();
            if (name.empty() || name.size() > 100 || !eq::validEmail(email) || pw.size() < 8 ||
                pw.size() > 128 || !session) {
                (*shared)(redirect("/register?err=invalid"));
                return;
            }
            std::string hash = eq::hashPassword(pw);
            // Self-registration always creates a student. Admins promote users later.
            app().getDbClient()->execSqlAsync(
                "INSERT INTO users (email, password_hash, full_name, role, lang) "
                "VALUES ($1, $2, $3, 'student', $4::lang_code) "
                "ON CONFLICT (email) DO NOTHING RETURNING id, role, full_name",
                [shared, session](const orm::Result &r) {
                    if (r.empty()) {
                        (*shared)(redirect("/register?err=exists"));
                        return;
                    }
                    startSession(session, r[0]["id"].as<int64_t>(), r[0]["role"].as<std::string>(),
                                 r[0]["full_name"].as<std::string>());
                    (*shared)(redirect("/dashboard"));
                },
                [shared](const orm::DrogonDbException &e) {
                    LOG_ERROR << "register failed: " << e.base().what();
                    (*shared)(redirect("/register?err=server"));
                },
                email, hash, name, lang);
        },
        {Post});

    app().registerHandler(
        "/logout",
        [](const HttpRequestPtr &req, Cb &&cb) {
            if (csrfOk(req)) req->session()->clear();
            cb(redirect("/"));
        },
        {Post});

    // ---------- Role-protected pages ----------
    app().registerHandler(
        "/dashboard",
        [](const HttpRequestPtr &req, Cb &&cb) {
            auto lang = detectLang(req);
            auto u = currentUser(req);
            if (!u.ok) { cb(redirect("/login")); return; }
            cb(htmlResp(lang, eq::dashboardPage(makeCtx(req, lang, u), u.name, u.role)));
        },
        {Get});

    app().registerHandler(
        "/admin/users",
        [](const HttpRequestPtr &req, Cb &&cb) {
            auto lang = detectLang(req);
            auto u = currentUser(req);
            if (!u.ok) { cb(redirect("/login")); return; }
            if (u.role != "admin") { cb(forbidden(req, lang, u)); return; }
            auto shared = std::make_shared<Cb>(std::move(cb));
            auto ctx = makeCtx(req, lang, u);
            std::string msg = req->getParameter("msg");
            app().getDbClient()->execSqlAsync(
                "SELECT id, full_name, email, role FROM users ORDER BY id",
                [shared, ctx, msg, lang](const orm::Result &r) {
                    std::vector<eq::UserRow> rows;
                    for (const auto &row : r) {
                        eq::UserRow x;
                        x.id = row["id"].as<int64_t>();
                        x.name = row["full_name"].as<std::string>();
                        x.email = row["email"].as<std::string>();
                        x.role = row["role"].as<std::string>();
                        rows.push_back(std::move(x));
                    }
                    (*shared)(htmlResp(lang, eq::usersPage(ctx, rows, msg)));
                },
                [shared](const orm::DrogonDbException &e) {
                    LOG_ERROR << "users query failed: " << e.base().what();
                    (*shared)(redirect("/dashboard"));
                });
        },
        {Get});

    app().registerHandler(
        "/admin/users/role",
        [](const HttpRequestPtr &req, Cb &&cb) {
            auto lang = detectLang(req);
            auto u = currentUser(req);
            if (!u.ok) { cb(redirect("/login")); return; }
            if (u.role != "admin") { cb(forbidden(req, lang, u)); return; }
            long long id = 0;
            std::string role = req->getParameter("role");
            bool roleOk = (role == "student" || role == "teacher" || role == "admin");
            if (!csrfOk(req) || !eq::parseId(req->getParameter("id"), id) || !roleOk) {
                cb(redirect("/admin/users?msg=invalid"));
                return;
            }
            if (id == u.id) { cb(redirect("/admin/users?msg=self")); return; }
            auto shared = std::make_shared<Cb>(std::move(cb));
            int64_t uid = id;
            app().getDbClient()->execSqlAsync(
                "UPDATE users SET role = $1::user_role WHERE id = $2",
                [shared](const orm::Result &) { (*shared)(redirect("/admin/users?msg=ok")); },
                [shared](const orm::DrogonDbException &e) {
                    LOG_ERROR << "role update failed: " << e.base().what();
                    (*shared)(redirect("/admin/users?msg=invalid"));
                },
                role, uid);
        },
        {Post});

    app().setDocumentRoot(staticDir)
        .addListener("0.0.0.0", static_cast<uint16_t>(std::stoi(port)))
        .setThreadNum(4)
        .run();
    return 0;
}
