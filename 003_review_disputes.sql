-- Phase 4: students can dispute a final grade once; teachers review the dispute.
ALTER TABLE grades ADD COLUMN IF NOT EXISTS dispute_reason TEXT;
ALTER TABLE grades ADD COLUMN IF NOT EXISTS disputed_at TIMESTAMPTZ;
