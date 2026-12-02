#!/usr/bin/env bash
# Phase 3 end-to-end: course -> assessment -> questions -> publish -> enroll -> submit -> auto-grade -> results.
set -euo pipefail
BASE=${BASE:-http://localhost:8080}
AE=${ADMIN_EMAIL:-admin@test.local}; AP=${ADMIN_PASSWORD:-Test-12345-Pass}
J=$(mktemp -d)
fail() { echo "E2E FAIL: $*"; exit 1; }
code() { curl -s -o /dev/null -w '%{http_code}' "$@"; }
csrf() { curl -s -b "$1" -c "$1" "$BASE/courses" | grep -o 'name="csrf" value="[a-f0-9]*"' | head -1 | sed 's/.*value="//;s/"//'; }
# POST and print the Location header
post() { local jar=$1; shift; curl -s -b "$jar" -c "$jar" -o /dev/null -D - "$@" | grep -i '^location:' | head -1 | tr -d '\r' | sed 's/^[Ll]ocation: *//'; }
idof() { sed -n 's/.*[?&]id=\([0-9]*\).*/\1/p' <<<"$1"; }

# --- admin (acts as teacher) ---
curl -s -c "$J/a" -o /dev/null -d "email=$AE&password=$AP" "$BASE/login"
TA=$(csrf "$J/a"); [ -n "$TA" ] || fail "no csrf token for admin"

L=$(post "$J/a" --data-urlencode "csrf=$TA" --data-urlencode "code=cs101" --data-urlencode "title_ar=مقدمة في البرمجة" --data-urlencode "title_en=Intro to Programming" --data-urlencode "description=demo" "$BASE/courses/new")
echo "new course -> $L"; CID=$(idof "$L"); [ -n "$CID" ] || fail "course not created"
grep -q 'msg=created' <<<"$L" || fail "course msg"

L=$(post "$J/a" --data-urlencode "csrf=$TA" --data-urlencode "code=CS101" --data-urlencode "title_ar=x" --data-urlencode "title_en=x" "$BASE/courses/new")
grep -q 'msg=exists' <<<"$L" || fail "duplicate course code should be rejected: $L"

L=$(post "$J/a" --data-urlencode "csrf=$TA" --data-urlencode "course_id=$CID" --data-urlencode "title=Midterm" --data-urlencode "duration=30" --data-urlencode "threshold=0.75" "$BASE/assessments/new")
echo "new assessment -> $L"; AID=$(idof "$L"); [ -n "$AID" ] || fail "assessment not created"

addq() { post "$J/a" --data-urlencode "csrf=$TA" --data-urlencode "assessment_id=$AID" "$@" "$BASE/questions/new"; }
L=$(addq --data-urlencode "type=mcq" --data-urlencode "body=Pick B" --data-urlencode $'options=A\nB\nC' --data-urlencode "correct=2" --data-urlencode "max_score=1"); grep -q 'msg=saved' <<<"$L" || fail "mcq: $L"
L=$(addq --data-urlencode "type=true_false" --data-urlencode "body=The sky is blue" --data-urlencode "correct=true" --data-urlencode "max_score=1"); grep -q 'msg=saved' <<<"$L" || fail "tf: $L"
L=$(addq --data-urlencode "type=short" --data-urlencode "body=Capital of France?" --data-urlencode "correct=Paris|باريس" --data-urlencode "max_score=1"); grep -q 'msg=saved' <<<"$L" || fail "short: $L"
L=$(addq --data-urlencode "type=essay" --data-urlencode "body=Explain recursion" --data-urlencode "max_score=1"); grep -q 'msg=saved' <<<"$L" || fail "essay: $L"
L=$(addq --data-urlencode "type=mcq" --data-urlencode "body=bad" --data-urlencode $'options=only one' --data-urlencode "correct=1" --data-urlencode "max_score=1"); grep -q 'msg=invalid' <<<"$L" || fail "invalid mcq should be rejected: $L"

[ "$(code -b "$J/a" "$BASE/assessment/manage?id=$AID")" = 200 ] || fail "manage page"

# --- student ---
EMAIL="stu$RANDOM@test.local"
curl -s -c "$J/s" -o /dev/null -d "full_name=E2E+Student&email=$EMAIL&password=Student-12345" "$BASE/register"
TS=$(csrf "$J/s"); [ -n "$TS" ] || fail "no csrf token for student"

# not published yet -> student cannot open it
L=$(curl -s -b "$J/s" -o /dev/null -D - "$BASE/assessment?id=$AID" | grep -i '^location:' | tr -d '\r')
[ -n "$L" ] || fail "unpublished assessment must redirect the student"

# publish, then enroll
L=$(post "$J/a" --data-urlencode "csrf=$TA" --data-urlencode "id=$AID" --data-urlencode "publish=true" "$BASE/assessments/publish"); grep -q 'msg=published' <<<"$L" || fail "publish: $L"
L=$(addq --data-urlencode "type=essay" --data-urlencode "body=late" --data-urlencode "max_score=1"); grep -q 'msg=locked' <<<"$L" || fail "adding to a published assessment must be locked: $L"

# not enrolled -> redirected
L=$(curl -s -b "$J/s" -o /dev/null -D - "$BASE/assessment?id=$AID" | grep -i '^location:' | tr -d '\r')
grep -q 'enroll_first' <<<"$L" || fail "not-enrolled student must be redirected: $L"

L=$(post "$J/s" --data-urlencode "csrf=$TS" --data-urlencode "course_id=$CID" "$BASE/courses/enroll"); grep -q 'msg=enrolled' <<<"$L" || fail "enroll: $L"

PAGE=$(curl -s -b "$J/s" "$BASE/assessment?id=$AID")
IDS=($(grep -o 'name="q_[0-9]*"' <<<"$PAGE" | sed 's/[^0-9]//g' | sort -un))
[ "${#IDS[@]}" -eq 4 ] || fail "expected 4 questions on the exam page, got ${#IDS[@]}"
grep -q 'Paris' <<<"$PAGE" && fail "correct answer leaked to the student"

L=$(post "$J/s" --data-urlencode "csrf=$TS" --data-urlencode "id=$AID" \
  --data-urlencode "q_${IDS[0]}=1" --data-urlencode "q_${IDS[1]}=true" --data-urlencode "q_${IDS[2]}= paris " --data-urlencode "q_${IDS[3]}=A function that calls itself" "$BASE/assessment/submit")
echo "submit -> $L"; grep -q "/result?id=$AID" <<<"$L" || fail "submit redirect: $L"

R=$(curl -s -b "$J/s" "$BASE/result?id=$AID")
grep -q '3 / 4' <<<"$R" || { echo "$R" | sed 's/<[^>]*>/ /g' | tr -s ' \n' | head -c 800; fail "expected score 3 / 4"; }

# second submit must not duplicate or fail
post "$J/s" --data-urlencode "csrf=$TS" --data-urlencode "id=$AID" --data-urlencode "q_${IDS[0]}=0" "$BASE/assessment/submit" >/dev/null
R=$(curl -s -b "$J/s" "$BASE/result?id=$AID"); grep -q '3 / 4' <<<"$R" || fail "resubmission changed the score"

# teacher/admin sees the submission
S=$(curl -s -b "$J/a" "$BASE/assessment/submissions?id=$AID")
grep -q "$EMAIL" <<<"$S" || fail "submission not listed for teacher"
grep -q '3 / 4' <<<"$S" || fail "teacher score view"

# role protection
[ "$(code -b "$J/s" "$BASE/assessment/manage?id=$AID")" = 403 ] || fail "student must get 403 on manage"
[ "$(code -b "$J/s" -d "csrf=$TS&code=HACK&title_ar=x&title_en=x" "$BASE/courses/new")" = 403 ] || fail "student must not create courses"
[ "$(code -b "$J/a" -d "csrf=bad&code=HACK&title_ar=x&title_en=x" "$BASE/courses/new")" = 302 ] || fail "bad csrf should redirect"
L=$(curl -s -b "$J/a" -o /dev/null -D - -d "csrf=bad&code=HACK2&title_ar=x&title_en=x" "$BASE/courses/new" | grep -i '^location:' | tr -d '\r')
grep -q 'msg=invalid' <<<"$L" || fail "bad csrf must be rejected: $L"
echo "E2E OK"
