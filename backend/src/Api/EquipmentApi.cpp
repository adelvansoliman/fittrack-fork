
#include "EquipmentApi.hpp"

#include <functional>
#include <optional>
#include <set>
#include <spanstream>
#include <string>
#include <vector>

#include "../../../shared/src/Structs/Equipment.h"
#include "../Util/DataTypeUtil.h"
#include "../Util/HttpUtils.h"
#include "../Util/JsonUtil.h"
#include "../Workout/EquipmentInUse.h"

namespace {

// Filters out equipment types that are not in the enum,
// returning an empty string for those.
std::string DBNameFromNumber(const int type) {
    if (type <= none || type > wheelRoller) {
        return "";
    }

    EquipmentType equipmentType = static_cast<EquipmentType>(type);
    return EquipmentTypeToDBName(equipmentType);
}

// Same, for the type in a request body.
std::string DBNameFromJson(const Json::Value &type) {
    if (type.isInt()) {
        return DBNameFromNumber(type.asInt());
    }
    else {
        return "";
    }
}

// Make sure the equipment amount is a whole number
// and not negative or zero.
bool IsValidAmount(const Json::Value &amount) {
    if (!amount.isInt()) {
        return false;
    }

    if (amount.asInt() <= 0) {
        return false;
    }

    return true;
}

// One item of a gym's list, ready to be saved.
struct Row {
    std::string name;
    int amount;
};

// Reads the list from a request body like
// {"equipment": [{"type": 5, "amount": 3}, ...]}.
// Gives nothing if anything in it is wrong,
// including the same type being listed twice.
std::optional<std::vector<Row>> ReadList(const Json::Value &body) {
    const Json::Value &list = body["equipment"];

    if (!list.isArray()) {
        return std::nullopt;
    }

    std::vector<Row> rows;
    std::set<std::string> seen;

    for (const auto &item : list) {
        if (!item.isObject()) {
            return std::nullopt;
        }

        const std::string name = DBNameFromJson(item["type"]);

        if (name.empty()) {
            return std::nullopt;
        }

        if (!IsValidAmount(item["amount"])) {
            return std::nullopt;
        }

        // insert gives false if this type was already in the list.
        if (!seen.insert(name).second) {
            return std::nullopt;
        }

        rows.push_back({name, item["amount"].asInt()});
    }

    return rows;
}

// Gives the id of the gym account with this username.
// If there's no such gym, it sends back 404 (no account)
// or 403 (not a gym) and gives nothing.
std::optional<int> FindGymOrSendError(
    const std::string &username,
    const HttpRequestPtr &req,
    std::function<void(const HttpResponsePtr &)> &callback) {

    const auto rows = app().getDbClient()->execSqlSync(
        "SELECT id, account_type FROM users WHERE username = $1",
        username
    );

    if (rows.empty()) {
        SendStatus(req, callback, k404NotFound);
        return std::nullopt;
    }

    if (rows[0]["account_type"].as<std::string>() != "gym") {
        SendStatus(req, callback, k403Forbidden);
        return std::nullopt;
    }

    int gymId = rows[0]["id"].as<int>();
    return gymId;
}

// Builds the gym's list the way the frontend reads it:
// {"equipment": [{"type": 5, "amount": 3}, ...]}.
// The database column for the amount is called count.
Json::Value ListJson(const orm::DbClientPtr &db, const int gymId) {
    const auto rows = db->execSqlSync(
        "SELECT equipment_type, count FROM gym_equipment "
        "WHERE user_id = $1 ORDER BY equipment_type",
        gymId
    );

    Json::Value list(Json::arrayValue);

    for (const auto &row : rows) {
        std::string name = row["equipment_type"].as<std::string>();

        EquipmentType type = DBNameToEquipmentType(name);

        int amount = row["count"].as<int>();

        Equipment equipment(type, amount);

        list.append(ToJson(equipment));
    }

    Json::Value json;
    json["equipment"] = list;
    return json;
}

// Sends a successful JSON response back to the frontend.
void SendJson(
    const Json::Value &json,
    const HttpRequestPtr &req,
    std::function<void(const HttpResponsePtr &)> &callback) {

    HttpResponsePtr response = HttpResponse::newHttpJsonResponse(json);

    SetCodeAndHeaders(
        response,
        req,
        callback,
        k200OK
    );
}

} // namespace

namespace api::v1 {

// Gets the gym's whole list.
void EquipmentApi::getEquipment(
    const HttpRequestPtr &req,
    std::function<void(const HttpResponsePtr &)> &&callback,
    std::string username) {

    const auto gymId = FindGymOrSendError(username, req, callback);

    if (!gymId.has_value()) {
        return;
    }

    Json::Value json = ListJson(app().getDbClient(), gymId.value());

    // Adds how many of each are in use by members' workouts right now,
    // like {"type": 4, "amount": 6, "in_use": 2}.
    const auto inUse = EquipmentInUse(gymId.value());
    for (auto &item : json["equipment"]) {
        const auto type = static_cast<EquipmentType>(item["type"].asInt());
        const auto used = inUse.find(EquipmentTypeToDBName(type));
        item["in_use"] = used == inUse.end() ? 0 : used->second;
    }

    SendJson(json, req, callback);
}

// Replaces the gym's whole list.
// The frontend sends the whole list every time something on the page changes.
void EquipmentApi::saveEquipment(
    const HttpRequestPtr &req,
    std::function<void(const HttpResponsePtr &)> &&callback,
    std::string username) {

    const auto gymId = FindGymOrSendError(username, req, callback);

    if (!gymId.has_value()) {
        return;
    }

    // A body that isn't JSON becomes empty JSON,
    // which fails the check below.
    Json::Value body;
    auto parsed = ParseJson(req);

    if (parsed.has_value()) {
        body = parsed.value();
    }

    const auto list = ReadList(body);

    if (!list.has_value()) {
        SendStatus(req, callback, k400BadRequest);
        return;
    }

    Json::Value saved;

    {
        // Everything done through the transaction is saved together.
        // If any of it fails, none of it is saved.
        const auto transaction = app().getDbClient()->newTransaction();

        transaction->execSqlSync(
            "DELETE FROM gym_equipment WHERE user_id = $1",
            gymId.value()
        );

        for (const auto &row : list.value()) {
            transaction->execSqlSync(
                "INSERT INTO gym_equipment (user_id, equipment_type, count) "
                "VALUES ($1, $2, $3)",
                gymId.value(),
                row.name,
                row.amount
            );
        }

        saved = ListJson(transaction, gymId.value());
    } // The transaction is saved when it goes away here.

    SendJson(saved, req, callback);
}

} // namespace api::v1
