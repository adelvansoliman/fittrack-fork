#include "WorkoutPlanModule.h"

#include <QNetworkReply>
#include <QUrl>
#include <QJsonArray>
#include <utility>

#include "../Util/HttpUtil.h"
#include "../Util/JsonUtil.h"

#include "../App.h"

void WorkoutPlanModule::CreateWorkoutPlan(QString newGym, QString primary, QString secondary) {


  auto url = GetHost();
  url.setPath("/api/v1/WorkoutApi/plan");
  const QNetworkRequest request(url);

  QJsonObject json;

  gym = std::move(newGym);
  json["gym"] = gym;
  json["primary"] = primary;
  json["secondary"] = secondary;

  const auto jsonDoc = QJsonDocument(json);

  QNetworkReply *reply = App::Get()->moduleController()->qnam()->post(
      request, jsonDoc.toJson());

  QObject::connect(reply, &QNetworkReply::finished, [=, this]() {
    const auto code =
      reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    if (code == 200) { // Successful
      hasWorkoutPlan = true;
      const auto returnedData = reply->readAll();
      const auto returnedJson = QJsonDocument::fromJson(returnedData);

      const auto jsonObject = returnedJson.object();

      exercises = ReadJsonAsExerciseArray(jsonObject);

      App::Get()->mainWindow()->homePage()->RefreshResumeWorkoutButton();
      App::Get()->mainWindow()->SetCurrentMenu(MenuType::resumeWorkout);
    }

    //TODO error reporting
  reply->deleteLater();
  });
}

void WorkoutPlanModule::GetGyms() {
  auto url = GetHost();
  url.setPath("/api/v1/WorkoutApi/gyms");
  const QNetworkRequest request(url);

  QNetworkReply *reply = App::Get()->moduleController()->qnam()->get(
      request);

  QObject::connect(reply, &QNetworkReply::finished, [=, this]() {
    const auto code =
      reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    if (code == 200) { // Successful
      const auto returnedData = reply->readAll();
      const auto returnedJson = QJsonDocument::fromJson(returnedData);

      const auto jsonObject = returnedJson.object();

      QJsonArray gymArray = jsonObject["gyms"].toArray();

      gyms.clear();
      for (auto entry : gymArray) {
        const auto userJson = entry.toObject();
        User user = {
          userJson["username"].toString().toStdString(),
          "",
          userJson["organization"].toString().toStdString(),
          AccountType::gym
        };
        gyms.push_back(user);
      }

      App::Get()->mainWindow()->createWorkout()->AddGymsToDrop();
    }

    //TODO error reporting
  reply->deleteLater();
  });
}

void WorkoutPlanModule::GetBodyParts() {
  auto url = GetHost();
  url.setPath("/api/v1/WorkoutApi/bodyparts");
  const QNetworkRequest request(url);

  QNetworkReply *reply = App::Get()->moduleController()->qnam()->get(
      request);

  QObject::connect(reply, &QNetworkReply::finished, [=, this]() {
    const auto code =
      reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    if (code == 200) { // Successful
      const auto returnedData = reply->readAll();
      const auto returnedJson = QJsonDocument::fromJson(returnedData);

      const auto jsonObject = returnedJson.object();

      bodyParts = ReadJsonAsStringArray(jsonObject["body_parts"]);

      App::Get()->mainWindow()->createWorkout()->AddBodyPartsToDrop();
    }

    //TODO error reporting
  reply->deleteLater();
  });
}

void WorkoutPlanModule::FinishWorkout() {
  exercises.erase(exercises.begin());

  // Tell the server which exercises are left, so it can mark the next one's
  // equipment as in use. An empty list ends the workout.
  auto url = GetHost();
  url.setPath("/api/v1/WorkoutApi/finish");
  const QNetworkRequest request(url);

  QJsonArray exerciseArray;
  for (const Exercise& ex : exercises) {
    exerciseArray.push_back(ex.id.c_str());
  }

  QJsonObject json;
  json["gym"] = gym;
  json["exercises"] = exerciseArray;

  // If the next exercise's equipment is all in use, the server sends a
  // replacement on free equipment, like Equipment in Use does.
  const std::string nextId = exercises.empty() ? "" : exercises.front().id;

  QNetworkReply *reply = App::Get()->moduleController()->qnam()->post(
      request, QJsonDocument(json).toJson());

  QObject::connect(reply, &QNetworkReply::finished, [=, this]() {
    const auto code =
      reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    if (code == 200) {
      const auto jsonObject = QJsonDocument::fromJson(reply->readAll()).object();

      // Only use it if the member is still on the exercise it replaces.
      if (jsonObject.contains("replacement") && !exercises.empty() &&
          exercises.front().id == nextId) {
        exercises.front() = ReadJsonAsExercise(jsonObject["replacement"].toObject());
        App::Get()->mainWindow()->resumeWorkout()->Refresh();
      }
    }
  reply->deleteLater();
  });

  if (exercises.empty()) {
    EndWorkoutPlan();
  }
}

void WorkoutPlanModule::SkipWorkout() {

  auto url = GetHost();
  url.setPath("/api/v1/WorkoutApi/swap");
  const QNetworkRequest request(url);

  QJsonObject json;

  Exercise toSkip = *exercises.begin();
  exercises.erase(exercises.begin());

  json["gym"] = gym;
  json["exercise"] = toSkip.id.c_str();

  QJsonArray exerciseArray;

  for (const Exercise& ex : exercises) {
    exerciseArray.push_back(ex.id.c_str());
  }

  json["skip"] = exerciseArray;

  const auto jsonDoc = QJsonDocument(json);

  QNetworkReply *reply = App::Get()->moduleController()->qnam()->post(
      request, jsonDoc.toJson());

  QObject::connect(reply, &QNetworkReply::finished, [=, this]() {
    const auto code =
      reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    if (code == 200) { // Successful
      hasWorkoutPlan = true;
      const auto returnedData = reply->readAll();
      const auto returnedJson = QJsonDocument::fromJson(returnedData);

      const auto jsonObject = returnedJson.object();

      auto exs = ReadJsonAsExerciseArray(jsonObject["options"]);
      if (!exs.empty()) {
        auto ex = *exs.begin();
        exercises.insert(exercises.begin(), ex);
      }
      else {
        if (exercises.empty()) {
          EndWorkoutPlan();
        }
      }

      App::Get()->mainWindow()->resumeWorkout()->Refresh();
    }

    //TODO error reporting
  reply->deleteLater();
  });
}

void WorkoutPlanModule::EndWorkoutPlan() {
  hasWorkoutPlan = false;
  App::Get()->mainWindow()->SetCurrentMenu(MenuType::homePage);
}

void WorkoutPlanModule::EraseAllData() {
  hasWorkoutPlan = false;
  exercises.clear();
}