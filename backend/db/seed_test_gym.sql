-- Test gym account for trying FitTrack locally.
-- Only load this into a test database: it makes an account with a known password.
--
-- Log in with:
--   username: testgym
--   password: fittrack-test-gym
--
-- Load it after schema.sql. Running it again changes nothing.
--   Docker Compose (bash):       docker compose exec -T db psql -U fittrack -d fittrack < backend/db/seed_test_gym.sql
--   Docker Compose (PowerShell): Get-Content backend/db/seed_test_gym.sql | docker compose exec -T db psql -U fittrack -d fittrack
--   Without Docker:              psql -d fittrack -f backend/db/seed_test_gym.sql

INSERT INTO users (username, password, organization, account_type)
VALUES ('testgym', 'fittrack-test-gym', 'Test Gym', 'gym')
ON CONFLICT (username) DO NOTHING;

-- Enough equipment for a plan for every body part.
-- equipment_type uses the exercise dataset's labels.
INSERT INTO gym_equipment (user_id, equipment_type, count)
SELECT users.id, equipment.equipment_type, equipment.count
FROM users,
     (VALUES ('barbell', 4),
             ('dumbbell', 20),
             ('ez barbell', 2),
             ('cable', 3),
             ('leverage machine', 6),
             ('smith machine', 2),
             ('kettlebell', 8),
             ('band', 10),
             ('stability ball', 4),
             ('stationary bike', 5)) AS equipment(equipment_type, count)
WHERE users.username = 'testgym' AND users.account_type = 'gym'
ON CONFLICT (user_id, equipment_type) DO NOTHING;
