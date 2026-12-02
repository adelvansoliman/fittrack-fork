#include "WorkoutApi.hpp"

#include <algorithm>
#include <filesystem>
#include <optional>
#include <random>
#include <set>
#include <spanstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "../../Util/DataTypeUtil.h"
#include "../../Util/HttpUtils.h"
#include "../../Workout/EquipmentInUse.h"
#include "../../Workout/WorkoutGenerator.h"

namespace {

static std::optional<Json::Value> ParseJson(const HttpRequestPtr &req) {
  Json::CharReaderBuilder builder;
  Json::Value json;
  std::string errors;

  std::ispanstream stream(req->body());

  if (!Json::parseFromStream(builder, stream, &json, &errors)) {
    return std::nullopt;
  }

  if (!json.isObject()) {
    return std::nullopt;
  }

  return json;
}

// Reads exercises.json the first time it's needed, from the same folders
// backend.cpp looks in for config.json.
static const std::vector<Exercise> &Exercises() {
  static const auto exercises = [] {
    for (std::string path :
         {"exercises.json", "assets/exercises.json", "../assets/exercises.json",
          "../../assets/exercises.json"}) {
      if (std::filesystem::exists(path)) {
        return LoadExercises(path);
      }
    }
    throw std::runtime_error("Could not find exercises.json");
  }();

  return exercises;
}

// Reads a body part like "chest". A missing one is "".
// Gives nothing if it isn't a string.
static std::optional<std::string> ReadPart(const Json::Value &part) {
  if (part.isNull()) {
    return "";
  }

  if (!part.isString()) {
    return std::nullopt;
  }

  return part.asString();
}

// Gives the first body part that isn't in the list, or "" if they all are.
static std::string FindUnknown(const std::vector<std::string> &parts) {
  const auto known = BodyParts(Exercises());
  for (const auto &part : parts) {
    if (!part.empty() && std::ranges::find(known, part) == known.end()) {
      return part;
    }
  }
  return "";
}

// Gives the id of the gym account with this username.
// If there's no such gym, it sends back 404 (no account)
// or 403 (not a gym) and gives nothing.
static std::optional<int>
FindGymOrSendError(const std::string &username, const HttpRequestPtr &req,
                   std::function<void(const HttpResponsePtr &)> &callback) {
  const auto rows = app().getDbClient()->execSqlSync(
      "SELECT id, account_type FROM users WHERE username = $1", username);

  if (rows.empty()) {
    SendStatus(req, callback, k404NotFound);
    return std::nullopt;
  }

  if (rows[0]["account_type"].as<std::string>() != "gym") {
    SendStatus(req, callback, k403Forbidden);
    return std::nullopt;
  }

  return rows[0]["id"].as<int>();
}

// The id of the logged-in account, or nothing if no one is logged in.
// Only logged-in members' workouts hold equipment.
static std::optional<int> LoggedInId(const HttpRequestPtr &req) {
  const auto session = req->session();
  if (!session) {
    return std::nullopt;
  }

  const auto authenticated = session->getOptional<bool>("authenticated");
  if (!authenticated || !*authenticated) {
    return std::nullopt;
  }

  return session->getOptional<int>("userId");
}

// The first exercise in a JSON list of exercise ids, or nullptr if the list
// is empty or the id isn't known.
static const Exercise *FirstExercise(const Json::Value &ids) {
  if (!ids.isArray() || ids.empty()) {
    return nullptr;
  }
  return FindExercise(Exercises(), (*ids.begin()).asString());
}

static Json::Value ToJson(const std::vector<std::string> &names) {
  Json::Value json(Json::arrayValue);
  for (const auto &name : names) {
    json.append(name);
  }
  return json;
}

static Json::Value ToJson(const Exercise &exercise) {
  Json::Value json;
  json["id"] = exercise.id;
  json["name"] = exercise.name;
  json["category"] = exercise.category;
  json["body_part"] = exercise.bodyPart;
  json["target"] = exercise.target;
  json["secondary_muscles"] = ToJson(exercise.secondaryMuscles);
  json["secondary_body_parts"] = ToJson(exercise.secondaryBodyParts);
  // The EquipmentType number. Body weight is 0.
  json["equipment"] =
      static_cast<int>(DBNameToEquipmentType(exercise.equipment));
  json["instructions"] = exercise.instructions;
  return json;
}

static void SendJson(const Json::Value &json, const HttpRequestPtr &req,
                     std::function<void(const HttpResponsePtr &)> &callback,
                     HttpStatusCode code = k200OK) {
  auto response = HttpResponse::newHttpJsonResponse(json);
  SetCodeAndHeaders(response, req, callback, code);
}

// Sends {"error": message} so the page can show what went wrong.
static void SendError(const std::string &message, const HttpRequestPtr &req,
                      std::function<void(const HttpResponsePtr &)> &callback,
                      HttpStatusCode code) {
  Json::Value json;
  json["error"] = message;
  SendJson(json, req, callback, code);
}

} // namespace

namespace api::v1 {

void WorkoutApi::getGyms(
    const HttpRequestPtr &req,
    std::function<void(const HttpResponsePtr &)> &&callback) {
  const auto rows = app().getDbClient()->execSqlSync(
      "SELECT username, COALESCE(organization, '') AS organization "
      "FROM users WHERE account_type = 'gym' ORDER BY username");

  Json::Value gyms(Json::arrayValue);
  for (const auto &row : rows) {
    Json::Value gym;
    gym["username"] = row["username"].as<std::string>();
    gym["organization"] = row["organization"].as<std::string>();
    gyms.append(gym);
  }

  Json::Value json;
  json["gyms"] = gyms;
  SendJson(json, req, callback);
}

void WorkoutApi::getBodyParts(
    const HttpRequestPtr &req,
    std::function<void(const HttpResponsePtr &)> &&callback) {
  Json::Value json;
  json["body_parts"] = ToJson(BodyParts(Exercises()));
  SendJson(json, req, callback);
}

void WorkoutApi::createPlan(
    const HttpRequestPtr &req,
    std::function<void(const HttpResponsePtr &)> &&callback) {

  // Turn the plain text into JSON.
  auto json = ParseJson(req);
  if (!json) {
    SendStatus(req, callback, k400BadRequest);
    return;
  }

  auto primary = ReadPart((*json)["primary"]);
  auto secondary = ReadPart((*json)["secondary"]);
  auto tertiary = ReadPart((*json)["tertiary"]);
  if (!primary || !secondary || !tertiary) {
    SendStatus(req, callback, k400BadRequest);
    return;
  }

  // Every body part has to be one the lists offer.
  auto unknown = FindUnknown({*primary, *secondary, *tertiary});
  if (!unknown.empty()) {
    SendError("Unknown body part: " + unknown, req, callback, k400BadRequest);
    return;
  }

  auto gymId = FindGymOrSendError((*json)["gym"].asString(), req, callback);
  if (!gymId) {
    return;
  }

  // Equipment that other members are all using is left out. The member's own
  // isn't counted as in use, since this plan replaces any plan they had.
  const auto memberId = LoggedInId(req);
  const auto equipment = FreeEquipment(*gymId, memberId.value_or(-1));

  // A random seed gives a different plan each time.
  auto plan = MakePlan(Exercises(), *primary, *secondary, *tertiary, equipment,
                       std::random_device()());
  if (!plan.error.empty()) {
    SendError(plan.error, req, callback, k422UnprocessableEntity);
    return;
  }

  // The member starts on the first exercise, so they hold its equipment.
  if (memberId) {
    HoldEquipment(*memberId, *gymId, &plan.exercises.front());
  }

  Json::Value exercises(Json::arrayValue);
  for (const auto &exercise : plan.exercises) {
    exercises.append(ToJson(exercise));
  }

  Json::Value result;
  result["exercises"] = exercises;
  SendJson(result, req, callback);
}

void WorkoutApi::swap(const HttpRequestPtr &req,
                      std::function<void(const HttpResponsePtr &)> &&callback) {

  // Turn the plain text into JSON.
  auto json = ParseJson(req);
  if (!json) {
    SendStatus(req, callback, k400BadRequest);
    return;
  }

  // Find the exercise being swapped out.
  const auto &allExercises = Exercises();
  auto current = FindExercise(allExercises, (*json)["exercise"].asString());
  if (!current) {
    SendStatus(req, callback, k404NotFound);
    return;
  }

  auto gymId = FindGymOrSendError((*json)["gym"].asString(), req, callback);
  if (!gymId) {
    return;
  }

  std::set<std::string> skip;
  for (const auto &id : (*json)["skip"]) {
    skip.insert(id.asString());
  }

  // Equipment that other members are all using isn't offered.
  const auto memberId = LoggedInId(req);
  const auto choices = SwapOptions(
      allExercises, *current, FreeEquipment(*gymId, memberId.value_or(-1)),
      skip);

  Json::Value options(Json::arrayValue);
  for (const auto &option : choices) {
    options.append(ToJson(option));
  }

  // The app puts the first option in place of the skipped exercise. With no
  // options, it moves on to the next exercise in the plan instead.
  if (memberId) {
    const Exercise *next =
        choices.empty() ? FirstExercise((*json)["skip"]) : &choices.front();
    HoldEquipment(*memberId, *gymId, next);
  }

  Json::Value result;
  result["options"] = options;
  SendJson(result, req, callback);
}

void WorkoutApi::finish(
    const HttpRequestPtr &req,
    std::function<void(const HttpResponsePtr &)> &&callback) {

  // Turn the plain text into JSON.
  auto json = ParseJson(req);
  if (!json) {
    SendStatus(req, callback, k400BadRequest);
    return;
  }

  const auto memberId = LoggedInId(req);
  if (!memberId) {
    SendStatus(req, callback, k401Unauthorized);
    return;
  }

  auto gymId = FindGymOrSendError((*json)["gym"].asString(), req, callback);
  if (!gymId) {
    return;
  }

  // The member moves on to the first exercise left and holds its equipment.
  // With none left, the workout is over and they hold nothing.
  const auto &left = (*json)["exercises"];
  const Exercise *next = FirstExercise(left);
  const Exercise *held = next;

  // If other members are using every unit of the next exercise's equipment,
  // the member is moved to an exercise that trains the same movement on free
  // equipment, the same one Equipment in Use would give. If there isn't one,
  // they keep the next exercise and wait for the equipment.
  Json::Value result(Json::objectValue);
  std::vector<Exercise> choices;
  if (next != nullptr) {
    const auto available = FreeEquipment(*gymId, *memberId);
    if (!CanDoWith(*next, available)) {
      std::set<std::string> skip;
      for (const auto &id : left) {
        skip.insert(id.asString());
      }

      choices = SwapOptions(Exercises(), *next, available, skip);
      if (!choices.empty()) {
        held = &choices.front();
        result["replacement"] = ToJson(*held);
      }
    }
  }

  HoldEquipment(*memberId, *gymId, held);

  SendJson(result, req, callback);
}

} // namespace api::v1
