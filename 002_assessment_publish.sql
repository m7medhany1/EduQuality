-- Phase 3: teachers prepare an assessment as a draft, then publish it to students.
ALTER TABLE assessments ADD COLUMN IF NOT EXISTS published BOOLEAN NOT NULL DEFAULT FALSE;
CREATE INDEX IF NOT EXISTS idx_assess_published ON assessments(course_id, published);
