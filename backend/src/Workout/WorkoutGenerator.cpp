#include "WorkoutGenerator.h"

#include <algorithm>
#include <fstream>
#include <map>
#include <random>
#include <stdexcept>

#include <json/json.h>

namespace {

// When nothing in a category can be done with the equipment, its backup is
// tried instead. Each backup works the same muscles.
const std::map<std::string, std::string> backups = {
    {"chest press", "incline chest press"},
    {"incline chest press", "chest press"},
    {"chest fly", "chest press"},
    {"shoulder press", "front raise"},
    {"lateral raise", "shoulder press"},
    {"front raise", "shoulder press"},
    {"rear delt", "row"},
    {"vertical pull", "row"},
    {"row", "vertical pull"},
    {"pullover", "vertical pull"},
    {"shrug", "row"},
    {"back extension", "hip hinge"},
    {"biceps curl", "vertical pull"},
    {"triceps extension", "triceps press"},
    {"triceps press", "triceps extension"},
    {"forearm", "vertical pull"}, // Pull-ups work the grip
    {"squat", "lunge"},
    {"lunge", "squat"},
    {"leg extension", "squat"},
    {"hip hinge", "glute bridge"},
    {"glute bridge", "hip hinge"},
    {"leg curl", "hip hinge"},
    {"calf raise", "lunge"},
    {"hip abduction", "glute bridge"},
    {"hip adduction", "lunge"},
    {"crunch", "leg raise"},
    {"leg raise", "crunch"},
    {"obliques", "crunch"},
    {"plank", "crunch"},
    {"cardio", "power"},
    {"power", "cardio"},
};

static bool CanDo(const Exercise &exercise,
                  const std::set<std::string> &equipment) {
  // "assisted" means a partner helps, so it doesn't need equipment either.
  return exercise.equipment == "body weight" ||
         exercise.equipment == "assisted" ||
         equipment.contains(exercise.equipment);
}

// How many exercises each part of a plan gets.
const int primaryCount = 3;
const int secondaryCount = 2;
const int tertiaryCount = 1;

// True if the exercise works the body part, as its own body part or through
// its secondary muscles.
static bool Works(const Exercise &exercise, const std::string &part) {
  return exercise.bodyPart == part ||
         std::ranges::find(exercise.secondaryBodyParts, part) !=
             exercise.secondaryBodyParts.end();
}

// How many of the body parts the exercise works.
static int CountWorked(const Exercise &exercise,
                       const std::set<std::string> &parts) {
  int count = 0;
  for (const auto &part : parts) {
    if (Works(exercise, part)) {
      count++;
    }
  }
  return count;
}

// Finds the exercise for a body part that works the most of the plan's
// body parts. Gives nullptr if nothing fits.
static const Exercise *Best(const std::vector<const Exercise *> &usable,
                            const std::string &part,
                            const std::set<std::string> &planParts,
                            const std::set<std::string> &used) {
  const Exercise *best = nullptr;
  int bestCount = -1;

  for (const auto *exercise : usable) {
    if (used.contains(exercise->id) || exercise->bodyPart != part) {
      continue;
    }

    int count = CountWorked(*exercise, planParts);
    if (count > bestCount) {
      best = exercise;
      bestCount = count;
    }
  }

  return best;
}

// Adds exercises for the body part until the plan has count of them, or
// nothing else fits. Gives how many the plan has.
static int Fill(Plan &plan, std::set<std::string> &used,
                const std::vector<const Exercise *> &usable,
                const std::string &part, int count,
                const std::set<std::string> &planParts) {
  // Only counts more than 0 when a body part is picked twice.
  int have = 0;
  for (const auto &exercise : plan.exercises) {
    if (exercise.bodyPart == part) {
      have++;
    }
  }

  while (have < count) {
    auto exercise = Best(usable, part, planParts, used);
    if (!exercise) {
      break;
    }
    plan.exercises.push_back(*exercise);
    used.insert(exercise->id);
    have++;
  }

  return have;
}

static Plan NoFit(const std::string &part) {
  return {{}, "No " + part + " exercise fits this gym's equipment"};
}

// Finds the exercises in the category that can be done with the equipment,
// leaving out the ids in skip.
static std::vector<Exercise> InCategory(const std::vector<Exercise> &exercises,
                                        const std::string &category,
                                        const std::set<std::string> &equipment,
                                        const std::set<std::string> &skip) {
  std::vector<Exercise> found;
  for (const auto &exercise : exercises) {
    if (exercise.category == category && CanDo(exercise, equipment) &&
        !skip.contains(exercise.id)) {
      found.push_back(exercise);
    }
  }
  return found;
}

// Same, but tries the category's backup if the category has nothing.
static std::vector<Exercise> Choices(const std::vector<Exercise> &exercises,
                                     const std::string &category,
                                     const std::set<std::string> &equipment,
                                     const std::set<std::string> &skip) {
  auto choices = InCategory(exercises, category, equipment, skip);
  if (choices.empty() && backups.contains(category)) {
    choices = InCategory(exercises, backups.at(category), equipment, skip);
  }
  return choices;
}

} // namespace

std::vector<Exercise> LoadExercises(const std::string &path) {
  // Throws if the file is missing or isn't JSON.
  std::ifstream file(path);
  Json::Value json;
  file >> json;

  if (!json.isArray()) {
    throw std::runtime_error(path + " should be a list of exercises");
  }

  std::vector<Exercise> exercises;
  for (const auto &item : json) {
    std::vector<std::string> muscles;
    for (const auto &muscle : item["secondary_muscles"]) {
      muscles.push_back(muscle.asString());
    }

    std::vector<std::string> parts;
    for (const auto &part : item["secondary_body_parts"]) {
      parts.push_back(part.asString());
    }

    exercises.push_back({item["id"].asString(), item["name"].asString(),
                         item["category"].asString(),
                         item["body_part"].asString(), item["target"].asString(),
                         muscles, parts, item["equipment"].asString(),
                         item["instructions"].asString()});
  }
  return exercises;
}

std::vector<std::string> BodyParts(const std::vector<Exercise> &exercises) {
  std::set<std::string> parts;
  for (const auto &exercise : exercises) {
    if (exercise.category != "other") {
      parts.insert(exercise.bodyPart);
    }
  }
  return {parts.begin(), parts.end()};
}

const Exercise *FindExercise(const std::vector<Exercise> &exercises,
                             const std::string &id) {
  for (const auto &exercise : exercises) {
    if (exercise.id == id) {
      return &exercise;
    }
  }
  return nullptr;
}

Plan MakePlan(const std::vector<Exercise> &exercises,
              const std::string &primary, const std::string &secondary,
              const std::string &tertiary,
              const std::set<std::string> &equipment, std::uint32_t seed) {
  if (primary.empty()) {
    return {{}, "Pick a primary body part"};
  }

  // Stretches and skills ("other") aren't used in plans. The rest are
  // shuffled so exercises that tie are picked at random.
  std::vector<const Exercise *> usable;
  for (const auto &exercise : exercises) {
    if (exercise.category != "other" && CanDo(exercise, equipment)) {
      usable.push_back(&exercise);
    }
  }
  std::mt19937 random(seed);
  std::ranges::shuffle(usable, random);

  // Exercises that also work the plan's other body parts are picked first.
  std::set<std::string> planParts = {primary};
  if (!secondary.empty()) {
    planParts.insert(secondary);
  }
  if (!tertiary.empty()) {
    planParts.insert(tertiary);
  }

  Plan plan;
  std::set<std::string> used; // Ids of the exercises in the plan

  if (Fill(plan, used, usable, primary, primaryCount, planParts) == 0) {
    return NoFit(primary);
  }

  if (!secondary.empty() &&
      Fill(plan, used, usable, secondary, secondaryCount, planParts) == 0) {
    return NoFit(secondary);
  }

  if (!tertiary.empty() &&
      Fill(plan, used, usable, tertiary, tertiaryCount, planParts) == 0) {
    return NoFit(tertiary);
  }

  return plan;
}

std::vector<Exercise> SwapOptions(const std::vector<Exercise> &exercises,
                                  const Exercise &current,
                                  const std::set<std::string> &equipment,
                                  const std::set<std::string> &skip) {
  // "other" is stretches and skills, so nothing in it is a fair swap.
  if (current.category == "other") {
    return {};
  }

  auto skipWithCurrent = skip;
  skipWithCurrent.insert(current.id);
  return Choices(exercises, current.category, equipment, skipWithCurrent);
}

bool CanDoWith(const Exercise &exercise,
               const std::set<std::string> &equipment) {
  return CanDo(exercise, equipment);
}
