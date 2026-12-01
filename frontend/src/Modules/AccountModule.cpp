#include "AccountModule.h"

#include <QDebug>
#include <QNetworkReply>
#include <QUrl>

#include "../Util/HttpUtil.h"
#include "../Util/JsonUtil.h"
#include "ModuleController.h"

#include "../App.h"

void AccountModule::AttemptLogIn(const User &user) {
  
  auto url = GetHost();
  url.setPath("/api/v1/UserApi/login");
  const QNetworkRequest request(url);

  const auto jsonDoc = QJsonDocument(ToJson(user));

  QNetworkReply *reply = App::Get()->moduleController()->qnam()->post(
      request, jsonDoc.toJson()); // TODO should be get or post?

  QObject::connect(reply, &QNetworkReply::finished, [=]() {
    const auto code =
      reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    if (code == 200) { // Successful
      //Get the new user data
        const auto returnedData = reply->readAll();
        const auto returnedJson = QJsonDocument::fromJson(returnedData);

        const auto jsonObject = returnedJson.object();

        const User readUser = ReadJsonAsUser(jsonObject);
      //Authentication is handled automatically

      //Set a bunch of stuff
        App::Get()->moduleController()->accountModule()->LogIn(readUser);
        App::Get()->mainWindow()->loginWindow()->accept();
        App::Get()->mainWindow()->loginWindow()->ClearFields();
        App::Get()->mainWindow()->SetCurrentMenu(MenuType::homePage);

        if (readUser.GetType() == AccountType::gym) {
          App::Get()->moduleController()->equipmentModule()->LoadEquipmentData(readUser);
        }
    }
    else if (code == 401) { // Incorrect
      App::Get()->mainWindow()->loginWindow()->ShowLogInError();
    }
    else {
      App::Get()->mainWindow()->loginWindow()->ShowGeneralError();
	}
  reply->deleteLater();
  });
}

void AccountModule::AttemptSignUp(const User &user) {
  auto url = GetHost();
  url.setPath("/api/v1/UserApi/register");
  const QNetworkRequest request(url);

  const auto jsonDoc = QJsonDocument(ToJson(user));

  QNetworkReply *reply =
      App::Get()->moduleController()->qnam()->post(request, jsonDoc.toJson());

  QObject::connect(reply, &QNetworkReply::finished, [=]() {
      auto code =
          reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    if (code == 201) { // Successful
      App::Get()->moduleController()->accountModule()->LogIn(user);
      App::Get()->mainWindow()->userRegistrationWindow()->ClearFields();
      App::Get()->mainWindow()->userRegistrationWindow()->accept();
      App::Get()->mainWindow()->SetCurrentMenu(MenuType::homePage);

      if (user.GetType() == AccountType::gym) {
        App::Get()->moduleController()->equipmentModule()->LoadEquipmentData(user);
      }
    } else if (code == 409) { // Account already exists error
      App::Get()
      ->mainWindow()
      ->userRegistrationWindow()
      ->ShowUsernameAlreadyExists();
    }
    else {
      App::Get()->mainWindow()->userRegistrationWindow()->ShowGeneralError();
  }
  reply->deleteLater();
  });
}

void AccountModule::LogIn(User user) {
  user.SetPassword(""); // Don't want to store the password.
  currentUser = user;
}

void AccountModule::LogOut() {
  currentUser = std::nullopt;

  auto url = GetHost();
  url.setPath("/api/v1/UserApi/logout");
  const QNetworkRequest request(url);

  App::Get()->moduleController()->qnam()->get(request);
  //We aren't going to do anything with this.

  App::Get()->moduleController()->equipmentModule()->EraseAllData();
  App::Get()->moduleController()->workoutPlanModule()->EraseAllData();
}

void AccountModule::ChangePassword(const std::string& newPassword) {
  auto url = GetHost();
  url.setPath("/api/v1/UserApi/password");
  const QNetworkRequest request(url);

  QJsonObject json;
  json["newPassword"] = QString(newPassword.c_str());

  const auto jsonDoc = QJsonDocument(json);

  QNetworkReply *reply = App::Get()->moduleController()->qnam()->post(
      request, jsonDoc.toJson());

  //QObject::connect(reply, &QNetworkReply::finished, [=]() {});
}

void AccountModule::ChangeOrganization(const std::string& newOrganization) {
  auto url = GetHost();
  url.setPath("/api/v1/UserApi/organization");
  const QNetworkRequest request(url);

  currentUser->SetOrganization(newOrganization);

  QJsonObject json;
  json["organization"] = QString(newOrganization.c_str());

  const auto jsonDoc = QJsonDocument(json);

  QNetworkReply *reply = App::Get()->moduleController()->qnam()->post(
      request, jsonDoc.toJson());

  //QObject::connect(reply, &QNetworkReply::finished, [=]() {});
}

void AccountModule::DeleteAccount() {
  if (!currentUser) {
    return;
  }

  auto url = GetHost();
  url.setPath("/api/v1/UserApi/delete");
  const QNetworkRequest request(url);

  // Read the username before clearing the user. Reading it after
  // currentUser is reset is undefined behavior.
  QJsonObject json;
  json["username"] = QString(currentUser->GetUsername().c_str());

  currentUser = std::nullopt;

  const auto jsonDoc = QJsonDocument(json);

  //Qt doesn't have built in support for the delete keyword, for some reason.
  QNetworkReply *reply = App::Get()->moduleController()->qnam()->post(
      request, jsonDoc.toJson());

  //QObject::connect(reply, &QNetworkReply::finished, [=]() {});
}