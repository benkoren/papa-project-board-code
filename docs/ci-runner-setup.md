# Forgejo Actions CI Runner Setup (Synology NAS)

This guide explains how to run a `forgejo-runner` on a Synology NAS using **Container Manager** (Docker Compose) so the workflow in `.forgejo/workflows/build.yml` automatically builds the `esp32c6` firmware with `espressif/idf:v5.5.2` and runs host unit tests on every push to `main` and on every pull request.

All hostnames, IPs, UUIDs, and tokens below are placeholders—replace them with your own values.

---

## 1. Enable Actions in Forgejo

1. **Instance level:** Ensure Forgejo has Actions enabled in `app.ini`:
   ```ini
   [actions]
   ENABLED = true
   ```
   (Restart Forgejo if you changed `app.ini`.)
2. **Repository level:** Open your repository in Forgejo -> **Settings** -> **Units** -> check **Enable Actions** and save.

---

## 2. Create a Runner in Forgejo

Create a runner at the instance level (available to all repos) or for a single repository:

- **Instance-wide:** Forgejo UI -> **Site Administration** -> **Actions** -> **Runners** -> **Create new runner**.
- **Single repository:** Repository -> **Settings** -> **Actions** -> **Runners** -> **Create new runner**.

Name the runner and create it. Forgejo displays the runner's **UUID** and **token**. The token is shown **only once**, so copy both values and put them directly into `config.yml` in the next step, replacing `<UUID>` and `<TOKEN>`. If you lose the token, reset the runner in the Forgejo UI to get a new one.

---

## 3. Prepare the Runner Folder and Configuration on Synology

SSH into your Synology NAS and create both persistent folders before starting the containers. Synology does not automatically create missing bind-mount folders:

```bash
mkdir -p /volume1/docker/forgejo-runner/data /volume1/docker/forgejo-runner/dind-storage
cd /volume1/docker/forgejo-runner
```

The runner image runs as user and group `1000:1000`. Give that user ownership of the runner's data folder, as in the upstream Forgejo Runner example:

```bash
sudo chown -R 1000:1000 /volume1/docker/forgejo-runner/data
```

Create `/volume1/docker/forgejo-runner/config.yml`:

```yaml
server:
  connections:
    synology:
      url: http://<FORGEJO_IP>:3000/
      uuid: <UUID>
      token: <TOKEN>

log:
  level: info

runner:
  file: /data/.runner
  capacity: 1
  timeout: 30m
  labels:
    - "docker:docker://node:20-bookworm"

container:
  network: ""
  privileged: false
  valid_volumes: []
```

Replace `<FORGEJO_IP>`, `<UUID>`, and `<TOKEN>` with your Forgejo server's address and the values from **Create new runner**. The runner reads this connection at startup; no separate registration command is needed.

The `docker` label is the one used by `.forgejo/workflows/build.yml`. Even though the default label image is `node:20-bookworm`, the workflow overrides it with `container: image: espressif/idf:v5.5.2`.

> **The token is a secret.** Keep `config.yml` readable only by root/administrators, checking both file permissions and Synology **File Station -> Properties -> Permission**. Never commit this file to a repository. The runner container runs as UID `1000` and needs to read the mounted file; if you restrict the file permissions, make sure the container user can still read it without making the file available to other users. If the token leaks, reset the runner from the Forgejo UI on the **Runners** page, update `config.yml` with the new credentials, and recreate the runner container.

---

## 4. Docker Compose with Docker-in-Docker (`dind`)

The runner uses Docker-in-Docker to isolate CI job containers from the NAS's other containers and volumes.

Create `/volume1/docker/forgejo-runner/docker-compose.yml`:

```yaml
services:
  dind:
    image: docker:27-dind
    container_name: forgejo-runner-dind
    restart: unless-stopped
    privileged: true
    environment:
      DOCKER_TLS_CERTDIR: ""
    volumes:
      - /volume1/docker/forgejo-runner/dind-storage:/var/lib/docker

  forgejo-runner:
    image: code.forgejo.org/forgejo/runner:13
    container_name: forgejo-runner
    restart: unless-stopped
    depends_on:
      - dind
    environment:
      DOCKER_HOST: tcp://dind:2375
    volumes:
      - /volume1/docker/forgejo-runner/data:/data
      - /volume1/docker/forgejo-runner/config.yml:/config.yml:ro
    command: ["forgejo-runner", "daemon", "--config", "/config.yml"]
```

---

## 5. Start and Verify the Runner

Start both services and follow the runner logs:

```bash
cd /volume1/docker/forgejo-runner
sudo docker compose up -d && sudo docker logs -f forgejo-runner
```

Press Ctrl+C to stop following the logs; the containers keep running. You can also start the stack through **Container Manager -> Project -> Create**, pointing at `/volume1/docker/forgejo-runner`.

1. In Forgejo -> **Settings -> Actions -> Runners** (or Site Administration -> Actions -> Runners), confirm your runner appears as **Idle** (green).
2. Check the status of both containers:
   ```bash
   sudo docker compose -f /volume1/docker/forgejo-runner/docker-compose.yml ps
   ```
3. Push a commit to `main` or open/update a pull request on this repository.
4. Open the repository's **Actions** tab and watch **Build and Host Tests**:
   - The first run will take a few minutes while Docker pulls `espressif/idf:v5.5.2`.
   - Subsequent runs reuse the cached image and should finish quickly.
   - Confirm both **Run host unit tests** and **Build firmware for esp32c6** pass.

After editing `config.yml`, apply the changes by recreating the runner container:

```bash
sudo docker compose -f /volume1/docker/forgejo-runner/docker-compose.yml up -d --force-recreate forgejo-runner
```

---

## 6. Troubleshooting

- **"runner registration token not found":** You're using the deprecated `register` flow or an old runner image. Use `code.forgejo.org/forgejo/runner:13`, create the runner with **Create new runner** in the Forgejo UI, and put its UUID and token in `server.connections` in `config.yml`.
- **"Bind mount failed: '/volume1/docker/forgejo-runner/dind-storage' does not exist":** Synology doesn't auto-create bind-mount folders. Create both folders, then start the stack again:
  ```bash
  mkdir -p /volume1/docker/forgejo-runner/data /volume1/docker/forgejo-runner/dind-storage
  cd /volume1/docker/forgejo-runner
  sudo docker compose up -d && sudo docker logs -f forgejo-runner
  ```
- **`cannot mkdir /data/.cache/act/...: Permission denied` ("Permission denied" under `/data/.cache/act`):** The runner runs as UID `1000` and cannot write to its data folder, typically because that folder was created by root. Fix the ownership, restart the runner, and rerun the failed workflow:
  ```bash
  sudo chown -R 1000:1000 /volume1/docker/forgejo-runner/data
  sudo docker restart forgejo-runner
  ```
