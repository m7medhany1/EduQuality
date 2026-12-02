// Shared web helpers: env, language, session user, CSRF, responses.
#pragma once
#include <drogon/drogon.h>

#include <cstdlib>
#include <functional>
#include <memory>
#include <string>

#include "html.h"
#include "security.h"

using namespace drogon;
using Cb = std::function<void(const HttpResponsePtr &)>;
using CbP = std::shared_ptr<Cb>;

inline std::string env(const char *key, const char *fallback) {
    const char *v = std::getenv(key);
    return (v && *v) ? v : fallback;
}

// Language: ?lang=ar|en -> cookie "lang" -> default "ar"
inline std::string detectLang(const HttpRequestPtr &req) {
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

inline Auth currentUser(const HttpRequestPtr &req) {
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

inline std::string csrfToken(const SessionPtr &s) {
    if (!s) return "";
    if (!s->find("csrf")) s->insert("csrf", eq::randomToken());
    return s->get<std::string>("csrf");
}

inline bool csrfOk(const HttpRequestPtr &req) {
    auto s = req->session();
    if (!s || !s->find("csrf")) return false;
    return eq::safeEqual(req->getParameter("csrf"), s->get<std::string>("csrf"));
}

inline void startSession(const SessionPtr &s, int64_t id, const std::string &role, const std::string &name) {
    s->erase("csrf");  // fresh CSRF token after login
    s->insert("uid", id);
    s->insert("role", role);
    s->insert("name", name);
}

inline eq::PageCtx makeCtx(const HttpRequestPtr &req, const std::string &lang, const Auth &u) {
    eq::PageCtx c;
    c.lang = lang;
    c.path = req->path();
    c.loggedIn = u.ok;
    c.role = u.role;
    c.csrf = u.ok ? csrfToken(req->session()) : "";
    return c;
}

inline HttpResponsePtr htmlResp(const std::string &lang, const std::string &body) {
    auto r = HttpResponse::newHttpResponse();
    r->setContentTypeCode(CT_TEXT_HTML);
    r->setBody(body);
    Cookie c("lang", lang);
    c.setPath("/");
    r->addCookie(c);
    return r;
}

inline HttpResponsePtr redirect(const std::string &url) {
    return HttpResponse::newRedirectionResponse(url);
}

inline HttpResponsePtr forbidden(const HttpRequestPtr &req, const std::string &lang, const Auth &u) {
    auto r = htmlResp(lang, eq::messagePage(makeCtx(req, lang, u), "forbidden"));
    r->setStatusCode(k403Forbidden);
    return r;
}
