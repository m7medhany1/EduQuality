-- EduQuality schema (PostgreSQL 14+)
BEGIN;

CREATE TYPE user_role     AS ENUM ('student', 'teacher', 'admin');
CREATE TYPE lang_code     AS ENUM ('ar', 'en');
CREATE TYPE question_type AS ENUM ('mcq', 'true_false', 'short', 'essay');
CREATE TYPE grade_status  AS ENUM ('auto_graded', 'needs_review', 'in_review', 'final', 'disputed');
CREATE TYPE submission_status AS ENUM ('in_progress', 'submitted', 'graded');

CREATE TABLE users (
    id            BIGSERIAL PRIMARY KEY,
    email         TEXT NOT NULL UNIQUE,
    password_hash TEXT NOT NULL,
    full_name     TEXT NOT NULL,
    role          user_role NOT NULL DEFAULT 'student',
    lang          lang_code NOT NULL DEFAULT 'ar',
    is_active     BOOLEAN NOT NULL DEFAULT TRUE,
    created_at    TIMESTAMPTZ NOT NULL DEFAULT now()
);

CREATE TABLE courses (
    id          BIGSERIAL PRIMARY KEY,
    code        TEXT NOT NULL UNIQUE,
    title_ar    TEXT NOT NULL,
    title_en    TEXT NOT NULL,
    description TEXT,
    teacher_id  BIGINT NOT NULL REFERENCES users(id),
    created_at  TIMESTAMPTZ NOT NULL DEFAULT now()
);

CREATE TABLE enrollments (
    course_id   BIGINT NOT NULL REFERENCES courses(id) ON DELETE CASCADE,
    student_id  BIGINT NOT NULL REFERENCES users(id) ON DELETE CASCADE,
    enrolled_at TIMESTAMPTZ NOT NULL DEFAULT now(),
    PRIMARY KEY (course_id, student_id)
);

CREATE TABLE assessments (
    id               BIGSERIAL PRIMARY KEY,
    course_id        BIGINT NOT NULL REFERENCES courses(id) ON DELETE CASCADE,
    title            TEXT NOT NULL,
    duration_minutes INT CHECK (duration_minutes > 0),
    opens_at         TIMESTAMPTZ,
    closes_at        TIMESTAMPTZ,
    review_threshold NUMERIC(3,2) NOT NULL DEFAULT 0.75, -- below this AI confidence -> human review
    created_by       BIGINT NOT NULL REFERENCES users(id),
    created_at       TIMESTAMPTZ NOT NULL DEFAULT now()
);

CREATE TABLE questions (
    id             BIGSERIAL PRIMARY KEY,
    assessment_id  BIGINT NOT NULL REFERENCES assessments(id) ON DELETE CASCADE,
    type           question_type NOT NULL,
    body           TEXT NOT NULL,
    options        JSONB,            -- for mcq / true_false
    correct_answer TEXT,             -- objective answer or model answer for essays
    rubric         TEXT,             -- grading criteria for AI/human on essays
    max_score      NUMERIC(6,2) NOT NULL DEFAULT 1,
    position       INT NOT NULL DEFAULT 0
);

CREATE TABLE submissions (
    id            BIGSERIAL PRIMARY KEY,
    assessment_id BIGINT NOT NULL REFERENCES assessments(id) ON DELETE CASCADE,
    student_id    BIGINT NOT NULL REFERENCES users(id),
    status        submission_status NOT NULL DEFAULT 'in_progress',
    started_at    TIMESTAMPTZ NOT NULL DEFAULT now(),
    submitted_at  TIMESTAMPTZ,
    UNIQUE (assessment_id, student_id)
);

CREATE TABLE answers (
    id            BIGSERIAL PRIMARY KEY,
    submission_id BIGINT NOT NULL REFERENCES submissions(id) ON DELETE CASCADE,
    question_id   BIGINT NOT NULL REFERENCES questions(id) ON DELETE CASCADE,
    answer_text   TEXT,
    UNIQUE (submission_id, question_id)
);

CREATE TABLE grades (
    id          BIGSERIAL PRIMARY KEY,
    answer_id   BIGINT NOT NULL UNIQUE REFERENCES answers(id) ON DELETE CASCADE,
    auto_score  NUMERIC(6,2),
    confidence  NUMERIC(3,2) CHECK (confidence BETWEEN 0 AND 1),
    ai_feedback TEXT,
    status      grade_status NOT NULL DEFAULT 'auto_graded',
    created_at  TIMESTAMPTZ NOT NULL DEFAULT now()
);

CREATE TABLE reviews (
    id          BIGSERIAL PRIMARY KEY,
    grade_id    BIGINT NOT NULL REFERENCES grades(id) ON DELETE CASCADE,
    reviewer_id BIGINT NOT NULL REFERENCES users(id),
    final_score NUMERIC(6,2) NOT NULL,
    notes       TEXT,
    reviewed_at TIMESTAMPTZ NOT NULL DEFAULT now()
);

CREATE TABLE quality_metrics (
    id            BIGSERIAL PRIMARY KEY,
    course_id     BIGINT REFERENCES courses(id) ON DELETE CASCADE,
    assessment_id BIGINT REFERENCES assessments(id) ON DELETE CASCADE,
    metric        TEXT NOT NULL,     -- e.g. pass_rate, avg_difficulty, ai_human_gap
    value         NUMERIC NOT NULL,
    computed_at   TIMESTAMPTZ NOT NULL DEFAULT now()
);

CREATE TABLE recommendations (
    id         BIGSERIAL PRIMARY KEY,
    user_id    BIGINT NOT NULL REFERENCES users(id) ON DELETE CASCADE,
    content    TEXT NOT NULL,
    reason     TEXT,
    created_at TIMESTAMPTZ NOT NULL DEFAULT now()
);

CREATE TABLE ai_chats (
    id         BIGSERIAL PRIMARY KEY,
    user_id    BIGINT NOT NULL REFERENCES users(id) ON DELETE CASCADE,
    created_at TIMESTAMPTZ NOT NULL DEFAULT now()
);

CREATE TABLE ai_messages (
    id         BIGSERIAL PRIMARY KEY,
    chat_id    BIGINT NOT NULL REFERENCES ai_chats(id) ON DELETE CASCADE,
    sender     TEXT NOT NULL CHECK (sender IN ('user', 'assistant')),
    content    TEXT NOT NULL,
    created_at TIMESTAMPTZ NOT NULL DEFAULT now()
);

CREATE INDEX idx_courses_teacher     ON courses(teacher_id);
CREATE INDEX idx_assess_course       ON assessments(course_id);
CREATE INDEX idx_questions_assess    ON questions(assessment_id);
CREATE INDEX idx_submissions_student ON submissions(student_id);
CREATE INDEX idx_grades_status       ON grades(status);
CREATE INDEX idx_metrics_course      ON quality_metrics(course_id, metric);

COMMIT;
