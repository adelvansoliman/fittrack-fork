#ifndef FITTRACK_EQUIPMENTINUSE_H
#define FITTRACK_EQUIPMENTINUSE_H

#include <map>
#include <set>
#include <string>

#include "../../../shared/src/Structs/Exercise.h"

// Tracks which of a gym's equipment is being used right now.
//
// Each member with a workout going holds the equipment their current exercise
// needs, saved in the active_workouts table. How much of the gym's equipment
// is in use is counted from those holds. A hold with no activity for 20
// minutes counts as abandoned, in case someone leaves without finishing.
//
// If the active_workouts table is missing (a database made before it was
// added), these log an error and act as if nothing is in use.
//
// They use the app's database client, which has one connection, so don't call
// them while a transaction is open: they would wait for it forever.

/// How many of each equipment type at the gym are in use, like {"cable": 2}.
/// The hold of exceptMember, if given, isn't counted.
std::map<std::string, int> EquipmentInUse(int gymId, int exceptMember = -1);

/// The equipment types the gym has at least one of that isn't in use.
/// The hold of exceptMember, if given, isn't counted.
std::set<std::string> FreeEquipment(int gymId, int exceptMember = -1);

/// Makes the member hold the equipment their current exercise needs at this
/// gym, in place of whatever they held before. nullptr means their workout is
/// over, so they hold nothing.
void HoldEquipment(int memberId, int gymId, const Exercise *current);

/// Frees whatever the member holds.
void ReleaseEquipment(int memberId);

#endif // FITTRACK_EQUIPMENTINUSE_H
