#pragma once
#include <string>

void registerCourseRoutes();  // courses, assessments, questions, submissions (Phase 3)
void registerReviewRoutes();  // review queue and disputes (Phase 4)
void registerAiRoutes();      // AI assistant and recommendations (Phase 5)
// Grades newly submitted essays with the AI in the background (Phase 5). No-op when the AI is not configured.
void scheduleEssayGrading(long long assessmentId, long long studentId, const std::string &lang);
