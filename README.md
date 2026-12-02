# FitTrack

## Downloading

Download via git:

```bash
git clone https://github.com/ChronoInferna/fittrack --config core.autocrlf=input
```

The configuration setting prevents a build crash on Windows.

## Running with Docker Compose

Build and start the database and FitTrack server in the background:

```bash
docker compose up --build -d
```

_(Note: if you omit `-d`, the terminal will stay attached after printing `Loading key from: assets/server.key`. That is normal, as the server is running and waiting for requests.)_

By default, the database name, username, and password are all `fittrack`. You can override them with environment variables or a `.env` file:

```bash
POSTGRES_USER=myuser POSTGRES_PASSWORD=mypass POSTGRES_DB=fittrack docker compose up --build -d
```

Once running, open the app in your browser:

- HTTP: `http://localhost:8443`
- HTTPS: `https://localhost:8080` (uses a self-signed certificate generated during the build)

You can also connect to the HTTPS port via the host's ip.
The application may not load if access via the HTTP port.

### Test gym account

`backend/db/seed_test_gym.sql` adds a gym account with equipment already set up. Its username and password are at the top of that file. Load it once the database is running:

```bash
docker compose exec -T db psql -U fittrack -d fittrack < backend/db/seed_test_gym.sql
```

In PowerShell:

```powershell
Get-Content backend/db/seed_test_gym.sql | docker compose exec -T db psql -U fittrack -d fittrack
```

To try making a workout plan, sign up for a regular user account in the app and pick "Test Gym".
Only load this file into a test database.

### Equipment in use

While a member is logged in and working through a plan, the equipment their current exercise needs counts as in use:

- Making a plan takes the first exercise's equipment.
- **Finished** frees it and takes the next exercise's. If other members are using all of that equipment, the next exercise is swapped for one on free equipment, as if you'd pressed **Equipment in Use**. Finishing the last exercise frees everything.
- **Equipment in Use** swaps to an exercise on equipment that's free, and takes that instead.
- Signing out frees everything. So does 20 minutes with no activity, in case someone leaves without finishing.

When every unit of a type is in use, new plans and swaps leave that type out until one is freed.
The app doesn't show the counts yet. To see them, open `/api/v1/EquipmentApi/<gym username>` in the browser, for example `https://localhost:8080/api/v1/EquipmentApi/testgym`, and look at `in_use`.

To try it, log in as two members at once, for example in a normal and a private Firefox window.

If your database was made before this feature, add the new table by loading the schema again. This keeps your data:

```powershell
Get-Content backend/db/schema.sql | docker compose exec -T db psql -U fittrack -d fittrack
```

To check status or stop everything:

```bash
docker compose ps
docker compose down
```

Add `-v` (`docker compose down -v`) if you also want to wipe the database volume (needed if you change `POSTGRES_USER`, `POSTGRES_PASSWORD`, or `POSTGRES_DB` after initial startup).

## Additional Notes

The config.json file should not be changed. It is used internally by the program and is managed by the docker.

Browsers will say that the connection is insecure because it uses self-signed certificates. 
Usually, if you click the right buttons, browsers will allow access.

The program is incompatible with certain browsers.
Known compatible browsers:
  - Firefox (Windows, Linux)
  - Safari (iOS)

Chrome on iOS is known to be incompatible with the user interface.
Chrome and Microsoft Edge (and likely all Chromium-based browsers) cannot load the app over HTTPS due to the self-signed certificates.
