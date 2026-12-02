-- Test gym account for trying FitTrack locally.
-- Only load this into a test database: it makes an account with a known password.
--
-- Log in with:
--   username: testgym
--   password: fittrack-test-gym
--
-- Load it after schema.sql. Running it again puts the equipment below back to
-- these counts and adds back any of it that was deleted. Other equipment is kept.
--   Docker Compose (bash):       docker compose exec -T db psql -U fittrack -d fittrack < backend/db/seed_test_gym.sql
--   Docker Compose (PowerShell): Get-Content backend/db/seed_test_gym.sql | docker compose exec -T db psql -U fittrack -d fittrack
--   Without Docker:              psql -d fittrack -f backend/db/seed_test_gym.sql

INSERT INTO users (username, password, organization, account_type)
VALUES ('testgym', 'fittrack-test-gym', 'Test Gym', 'gym')
ON CONFLICT (username) DO NOTHING;

-- Enough equipment for a plan for every body part, including every kind of
-- machine the app knows about.
-- equipment_type uses the exercise dataset's labels.
INSERT INTO gym_equipment (user_id, equipment_type, count)
SELECT users.id, equipment.equipment_type, equipment.count
FROM users,
     (VALUES -- Machines
             ('leverage machine', 12),
             ('cable', 6),
             ('smith machine', 4),
             ('sled machine', 2),
             ('stationary bike', 8),
             ('elliptical machine', 6),
             ('stepmill machine', 4),
             ('skierg machine', 3),
             ('upper body ergometer', 2),
             -- Free weights and accessories
             ('barbell', 4),
             ('dumbbell', 20),
             ('ez barbell', 2),
             ('kettlebell', 8),
             ('band', 10),
             ('stability ball', 4)) AS equipment(equipment_type, count)
WHERE users.username = 'testgym' AND users.account_type = 'gym'
ON CONFLICT (user_id, equipment_type) DO UPDATE SET count = EXCLUDED.count;
