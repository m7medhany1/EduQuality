-- Phase 5: recommendations are tied to the assessment that produced them.
ALTER TABLE recommendations ADD COLUMN IF NOT EXISTS assessment_id BIGINT REFERENCES assessments(id) ON DELETE CASCADE;
CREATE INDEX IF NOT EXISTS idx_recs_user ON recommendations(user_id, created_at DESC);
