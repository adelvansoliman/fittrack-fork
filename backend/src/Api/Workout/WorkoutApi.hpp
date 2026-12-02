#pragma once

#include <drogon/HttpController.h>

using namespace drogon;

namespace api::v1 {

/// The routes behind the Create Workout page.
class WorkoutApi : public HttpController<WorkoutApi> {

public:
  METHOD_LIST_BEGIN
  METHOD_ADD(WorkoutApi::getGyms, "/gyms", Get, Options);
  METHOD_ADD(WorkoutApi::getBodyParts, "/bodyparts", Get, Options);
  METHOD_ADD(WorkoutApi::createPlan, "/plan", Post, Options);
  METHOD_ADD(WorkoutApi::swap, "/swap", Post, Options);
  METHOD_ADD(WorkoutApi::finish, "/finish", Post, Options);
  METHOD_LIST_END

  /// Gives the gyms for the Gym list:
  /// {"gyms": [{"username": "testgym", "organization": "Test Gym"}, ...]}
  void getGyms(const HttpRequestPtr &req,
               std::function<void(const HttpResponsePtr &)> &&callback);

  /// Gives the body parts for the primary, secondary and tertiary lists:
  /// {"body_parts": ["back", "cardio", "chest", ...]}
  void getBodyParts(const HttpRequestPtr &req,
                    std::function<void(const HttpResponsePtr &)> &&callback);

  /// Body: {"gym": "testgym", "primary": "chest",
  ///        "secondary": "upper arms", "tertiary": "shoulders"}
  /// secondary and tertiary can be left out.
  /// Gives {"exercises": [...]}, leaving out equipment other members are
  /// all using. A logged-in member now holds the first exercise's equipment.
  /// If no plan fits, it sends 422 with {"error": "..."}.
  void createPlan(const HttpRequestPtr &req,
                  std::function<void(const HttpResponsePtr &)> &&callback);

  /// Body: {"gym": "testgym", "exercise": "0025", "skip": ["0031"]}
  /// Gives {"options": [...]}, the exercises that can replace this one with
  /// the gym's free equipment. Put the rest of the plan in skip, in order, so
  /// it isn't offered again. A logged-in member now holds the first option's
  /// equipment, or the next exercise's if there are no options.
  void swap(const HttpRequestPtr &req,
            std::function<void(const HttpResponsePtr &)> &&callback);

  /// Called when a member finishes an exercise.
  /// Body: {"gym": "testgym", "exercises": ["0031", ...]}, the exercises left
  /// in the plan, in order. The member now holds the first one's equipment.
  /// An empty list ends the workout and frees what they held.
  /// If other members are using all of the first one's equipment, it gives
  /// {"replacement": {...}}, an exercise on free equipment to do instead,
  /// and the member holds that one's equipment. Otherwise it gives {}.
  /// Sends 401 if no one is logged in.
  void finish(const HttpRequestPtr &req,
              std::function<void(const HttpResponsePtr &)> &&callback);
};

} // namespace api::v1
