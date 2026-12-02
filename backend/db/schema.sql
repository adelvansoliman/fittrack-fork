-- FitTrack database schema (PostgreSQL).
-- Load it into your local database with:
-- psql -d fittrack -f backend/db/schema.sql

CREATE TABLE IF NOT EXISTS users (
  id            SERIAL PRIMARY KEY,
  username      VARCHAR(255) NOT NULL UNIQUE,
  password      VARCHAR(255) NOT NULL,
  organization  VARCHAR(100), -- Only used by gym accounts
  account_type  VARCHAR(20)  NOT NULL
                CHECK (account_type IN ('user', 'gym'))
);

CREATE TABLE IF NOT EXISTS muscle_groups (
    id   SERIAL PRIMARY KEY,
    name VARCHAR(255) NOT NULL UNIQUE
);

CREATE TABLE IF NOT EXISTS workouts (
    id   SERIAL PRIMARY KEY,
    name VARCHAR(255) NOT NULL
);

CREATE TABLE IF NOT EXISTS workout_muscle_groups (
    workout_id      INTEGER REFERENCES workouts(id) ON DELETE CASCADE,
    muscle_group_id INTEGER REFERENCES muscle_groups(id) ON DELETE CASCADE,

    PRIMARY KEY (workout_id, muscle_group_id)
);

-- The equipment each gym has. equipment_type uses the exercise dataset's labels,
-- e.g. "leverage machine", so workouts can be matched against it.
CREATE TABLE IF NOT EXISTS gym_equipment (
    user_id        INTEGER      NOT NULL REFERENCES users(id) ON DELETE CASCADE,
    equipment_type VARCHAR(50)  NOT NULL,
    count          INTEGER      NOT NULL CHECK (count > 0),
    -- No longer used: how much is in use is counted from active_workouts.
    -- It's kept so older versions of the backend still work with this database.
    in_use         INTEGER      NOT NULL DEFAULT 0,

    PRIMARY KEY (user_id, equipment_type)
);

-- Adds in_use to databases made before it existed.
ALTER TABLE gym_equipment ADD COLUMN IF NOT EXISTS in_use INTEGER NOT NULL DEFAULT 0;

-- The equipment each member with a workout going is using right now: what
-- their current exercise needs. A gym's equipment in use is counted from these.
-- A row with no activity for 20 minutes counts as abandoned.
CREATE TABLE IF NOT EXISTS active_workouts (
    user_id        INTEGER      PRIMARY KEY REFERENCES users(id) ON DELETE CASCADE,
    gym_id         INTEGER      NOT NULL REFERENCES users(id) ON DELETE CASCADE,
    -- Uses the exercise dataset's labels, like "cable". "body weight" isn't in
    -- any gym's list, so those exercises don't use up the gym's equipment.
    equipment_type VARCHAR(50)  NOT NULL,
    updated_at     TIMESTAMPTZ  NOT NULL DEFAULT now()
);
