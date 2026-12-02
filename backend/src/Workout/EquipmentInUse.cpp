#include "EquipmentInUse.h"

#include <drogon/drogon.h>
#include <drogon/orm/Exception.h>

using namespace drogon;

std::map<std::string, int> EquipmentInUse(const int gymId,
                                          const int exceptMember) {
  std::map<std::string, int> inUse;

  try {
    // The 20 minutes matches the session timeout in backend.cpp.
    const auto rows = app().getDbClient()->execSqlSync(
        "SELECT equipment_type, COUNT(*)::int AS in_use "
        "FROM active_workouts "
        "WHERE gym_id = $1 AND user_id <> $2 "
        "AND updated_at > now() - interval '20 minutes' "
        "GROUP BY equipment_type",
        gymId, exceptMember);

    for (const auto &row : rows) {
      inUse[row["equipment_type"].as<std::string>()] = row["in_use"].as<int>();
    }
  } catch (const orm::DrogonDbException &e) {
    LOG_ERROR << "Could not count equipment in use: " << e.base().what();
  }

  return inUse;
}

std::set<std::string> FreeEquipment(const int gymId, const int exceptMember) {
  const auto inUse = EquipmentInUse(gymId, exceptMember);

  const auto rows = app().getDbClient()->execSqlSync(
      "SELECT equipment_type, count FROM gym_equipment WHERE user_id = $1",
      gymId);

  std::set<std::string> available;
  for (const auto &row : rows) {
    const auto type = row["equipment_type"].as<std::string>();
    const auto used = inUse.find(type);
    const int usedCount = used == inUse.end() ? 0 : used->second;

    if (row["count"].as<int>() > usedCount) {
      available.insert(type);
    }
  }
  return available;
}

void HoldEquipment(const int memberId, const int gymId,
                   const Exercise *current) {
  if (current == nullptr) {
    ReleaseEquipment(memberId);
    return;
  }

  try {
    // Body weight exercises hold "body weight", which no gym has in its list,
    // so they don't take any of the gym's equipment.
    app().getDbClient()->execSqlSync(
        "INSERT INTO active_workouts (user_id, gym_id, equipment_type) "
        "VALUES ($1, $2, $3) "
        "ON CONFLICT (user_id) DO UPDATE SET gym_id = EXCLUDED.gym_id, "
        "equipment_type = EXCLUDED.equipment_type, updated_at = now()",
        memberId, gymId, current->equipment);
  } catch (const orm::DrogonDbException &e) {
    LOG_ERROR << "Could not mark equipment as in use: " << e.base().what();
  }
}

void ReleaseEquipment(const int memberId) {
  try {
    app().getDbClient()->execSqlSync(
        "DELETE FROM active_workouts WHERE user_id = $1", memberId);
  } catch (const orm::DrogonDbException &e) {
    LOG_ERROR << "Could not free equipment: " << e.base().what();
  }
}
