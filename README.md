# EduQuality 🎓

منصة تقييم وضمان جودة التعليم بالذكاء الاصطناعي — C++20 (Drogon) + PostgreSQL.
AI-powered assessment & education quality platform.

## التشغيل من المتصفح (GitHub Codespaces)
1. على صفحة المستودع: **Code → Codespaces → Create codespace on main**
2. انتظر انتهاء الإعداد التلقائي (يبني المشروع ويجهز PostgreSQL).
3. شغّل: `./build/eduquality`
4. افتح المنفذ 8080 من تبويب **Ports**.

## التشغيل بـ Docker
```
docker compose up --build
```
ثم افتح http://localhost:8080

## الهيكل
- `src/` كود C++
- `static/` ملفات CSS
- `db/migrations/` ملفات PostgreSQL
- `.github/workflows/ci.yml` بناء واختبار تلقائي

## خارطة الطريق
المرحلة 1 ✅ الهيكل | 2 ✅ المصادقة والصلاحيات | 3 الاختبارات والتصحيح الآلي | 4 المراجعة البشرية | 5 المساعد الذكي | 6 لوحة الجودة

## المرحلة 2: الدخول والصلاحيات
- تسجيل حساب جديد (يُنشأ دائمًا كطالب)، دخول، خروج، جلسات 2 ساعة.
- كلمات المرور بـ PBKDF2-SHA256 مع salt، وحماية CSRF على النماذج الحساسة.
- المدير يغيّر أدوار المستخدمين من `/admin/users`.
- أول مدير: شغّل التطبيق بالمتغيرين `ADMIN_EMAIL` و`ADMIN_PASSWORD`:
```
ADMIN_EMAIL=admin@eduquality.local ADMIN_PASSWORD='ChangeMe-12345' ./build/eduquality
```
