#!/usr/bin/env bash
# Phase 5 end-to-end against the local mock AI (scripts/mock_ai.py): AI essay grading, spot check, chat, recommendations.
set -euo pipefail
BASE=${BASE:-http://localhost:8080}
AE=${ADMIN_EMAIL:-admin@test.local}; AP=${ADMIN_PASSWORD:-Test-12345-Pass}
J=$(mktemp -d)
fail() { echo "E2E-AI FAIL: $*"; exit 1; }
code() { curl -s -o /dev/null -w '%{http_code}' "$@"; }
csrf() { curl -s -b "$1" -c "$1" "$BASE/courses" | grep -o 'name="csrf" value="[a-f0-9]*"' | head -1 | sed 's/.*value="//;s/"//'; }
post() { local jar=$1; shift; curl -s -b "$jar" -c "$jar" -o /dev/null -D - "$@" | grep -i '^location:' | head -1 | tr -d '\r' | sed 's/^[Ll]ocation: *//'; }
idof() { sed -n 's/.*[?&]id=\([0-9]*\).*/\1/p' <<<"$1"; }

curl -s -c "$J/a" -o /dev/null -d "email=$AE&password=$AP" "$BASE/login"
TA=$(csrf "$J/a"); [ -n "$TA" ] || fail "no admin csrf"

L=$(post "$J/a" --data-urlencode "csrf=$TA" --data-urlencode "code=AI$RANDOM" --data-urlencode "title_ar=ذكاء" --data-urlencode "title_en=AI course" "$BASE/courses/new"); CID=$(idof "$L"); [ -n "$CID" ] || fail "course: $L"
L=$(post "$J/a" --data-urlencode "csrf=$TA" --data-urlencode "course_id=$CID" --data-urlencode "title=AI exam" --data-urlencode "threshold=0.75" "$BASE/assessments/new"); AID=$(idof "$L"); [ -n "$AID" ] || fail "assessment: $L"
addq() { post "$J/a" --data-urlencode "csrf=$TA" --data-urlencode "assessment_id=$AID" "$@" "$BASE/questions/new"; }
addq --data-urlencode "type=mcq" --data-urlencode "body=Pick B" --data-urlencode $'options=A\nB\nC' --data-urlencode "correct=2" --data-urlencode "max_score=1" >/dev/null
addq --data-urlencode "type=essay" --data-urlencode "body=Explain recursion" --data-urlencode "rubric=Mention self-reference" --data-urlencode "max_score=1" >/dev/null
addq --data-urlencode "type=essay" --data-urlencode "body=Describe a stack" --data-urlencode "max_score=1" >/dev/null
post "$J/a" --data-urlencode "csrf=$TA" --data-urlencode "id=$AID" --data-urlencode "publish=true" "$BASE/assessments/publish" >/dev/null

EMAIL="ai$RANDOM@test.local"
curl -s -c "$J/s" -o /dev/null -d "full_name=AI+Student&email=$EMAIL&password=Student-12345" "$BASE/register"
TS=$(csrf "$J/s")
post "$J/s" --data-urlencode "csrf=$TS" --data-urlencode "course_id=$CID" "$BASE/courses/enroll" >/dev/null
PAGE=$(curl -s -b "$J/s" "$BASE/assessment?id=$AID")
IDS=($(grep -o 'name="q_[0-9]*"' <<<"$PAGE" | sed 's/[^0-9]//g' | sort -un))
[ "${#IDS[@]}" -eq 3 ] || fail "expected 3 questions, got ${#IDS[@]}"

# mcq wrong; essay 1 normal (AI: 1/1 at 0.9 confidence); essay 2 contains LOWCONF (AI: 0.5 at 0.3 confidence)
post "$J/s" --data-urlencode "csrf=$TS" --data-urlencode "id=$AID" --data-urlencode "q_${IDS[0]}=0" \
  --data-urlencode "q_${IDS[1]}=Recursion is a function calling itself" --data-urlencode "q_${IDS[2]}=LOWCONF a stack is LIFO" "$BASE/assessment/submit" >/dev/null

# the AI runs in the background: wait for the confident essay to be auto-graded
R=""
for i in $(seq 1 20); do
  R=$(curl -s -b "$J/s" "$BASE/result?id=$AID")
  grep -q '1 / 3' <<<"$R" && break
  sleep 1
done
grep -q '1 / 3' <<<"$R" || fail "confident essay should be auto-graded (expected 1 / 3)"
grep -q 'Mock feedback' <<<"$R" || fail "AI feedback should be visible for an auto-graded answer"
grep -q 'Needs teacher' <<<"$R" && fail "a low-confidence AI suggestion must stay hidden from the student"

# the low-confidence essay waits in the queue, with the AI suggestion visible to the teacher
Q=$(curl -s -b "$J/a" "$BASE/reviews")
GID=$(grep -o '/review?id=[0-9]*' <<<"$Q" | head -1 | sed 's/.*=//')
[ -n "$GID" ] || fail "low-confidence essay should be in the review queue"
P=""
for i in $(seq 1 20); do
  P=$(curl -s -b "$J/a" "$BASE/review?id=$GID")
  grep -q 'Needs teacher' <<<"$P" && break
  sleep 1
done
grep -q 'Needs teacher' <<<"$P" || fail "teacher should see the AI suggestion on the review page"
grep -q 'value="0.5"' <<<"$P" || fail "the AI score should pre-fill the review form"

# spot-check section lists the auto-graded answer
[ "$(grep -o '/review?id=[0-9]*' <<<"$Q" | sort -u | wc -l)" -ge 2 ] || fail "spot-check sample should list the auto-graded answer"

# an AI-graded answer can be disputed once
DGS=($(grep -o 'name="grade_id" value="[0-9]*"' <<<"$R" | sed 's/[^0-9]//g'))
[ "${#DGS[@]}" -ge 2 ] || fail "dispute forms expected for the mcq and the AI-graded essay"
L=$(post "$J/s" --data-urlencode "csrf=$TS" --data-urlencode "grade_id=${DGS[1]}" --data-urlencode "assessment_id=$AID" --data-urlencode "reason=I disagree with the AI" "$BASE/grades/dispute")
grep -q 'msg=dispute_sent' <<<"$L" || fail "dispute of an AI-graded answer: $L"

# recommendations (AI) for the weak mcq
L=$(post "$J/s" --data-urlencode "csrf=$TS" --data-urlencode "assessment_id=$AID" "$BASE/recommendations/generate")
grep -q 'msg=rec_saved' <<<"$L" || fail "recommendations: $L"
RC=$(curl -s -b "$J/s" "$BASE/recommendations")
grep -q 'Review recursion basics' <<<"$RC" || fail "AI recommendations should be listed"
[ "$(code -b "$J/a" "$BASE/recommendations")" = 403 ] || fail "recommendations are for students only"

# chat assistant
[ "$(code "$BASE/assistant")" = 302 ] || fail "anonymous users must be redirected from /assistant"
L=$(post "$J/s" --data-urlencode "csrf=$TS" --data-urlencode "message=hello assistant" "$BASE/assistant/ask")
grep -q '/assistant' <<<"$L" && ! grep -q 'msg=' <<<"$L" || fail "chat ask: $L"
C=$(curl -s -b "$J/s" "$BASE/assistant")
grep -q 'hello assistant' <<<"$C" && grep -q 'MOCK-REPLY' <<<"$C" || fail "chat history should show both messages"
L=$(post "$J/s" --data-urlencode "csrf=$TS" --data-urlencode "message=   " "$BASE/assistant/ask"); grep -q 'msg=empty' <<<"$L" || fail "empty message: $L"
L=$(post "$J/s" --data-urlencode "csrf=bad" --data-urlencode "message=hi" "$BASE/assistant/ask"); grep -q 'msg=invalid' <<<"$L" || fail "bad csrf on chat: $L"
L=$(post "$J/s" --data-urlencode "csrf=$TS" "$BASE/assistant/new"); grep -q '/assistant' <<<"$L" || fail "new chat"
C=$(curl -s -b "$J/s" "$BASE/assistant")
grep -q 'hello assistant' <<<"$C" && fail "a new chat must start empty"
echo "E2E-AI OK"
