# Forgejo Actions CI Runner Setup (Synology NAS)

This guide explains how to run a `forgejo-runner` on a Synology NAS using **Container Manager** (Docker Compose) so the workflow in `.forgejo/workflows/build.yml` automatically builds the `esp32c6` firmware with `espressif/idf:v5.5.2` and runs host unit tests on every push and pull request.

All hostnames, IPs, and tokens below are placeholders—replace them with your own LAN values.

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

## 2. Create a Runner Registration Token

You can register a runner at the instance level (available to all repos) or for a single repository:

- **Instance-wide:** Forgejo UI -> **Site Administration** -> **Actions** -> **Runners** -> **Create new runner** -> copy the token.
- **Single repository:** Repository -> **Settings** -> **Actions** -> **Runners** -> **Create new runner** -> copy the token.

Keep this value handy as `<REGISTRATION_TOKEN>`.

---

## 3. Choose How Job Containers Run (Docker Socket vs DinD)

The workflow uses `container: image: espressif/idf:v5.5.2`, so `forgejo-runner` must be able to start Docker containers. There are two common ways to do this on Synology:

| Approach | How it works | Pros | Cons / Trade-offs |
| --- | --- | --- | --- |
| **Option A: Host Docker socket** (recommended for a private LAN NAS) | Mount `/var/run/docker.sock` into `forgejo-runner`. | Simpler setup; reuses the NAS's Docker image cache (fast builds after the first ~3 GB `espressif/idf:v5.5.2` pull); no nested storage driver overhead. | A container with access to `/var/run/docker.sock` effectively has root-equivalent control over Docker on the NAS. Acceptable for a private, trusted LAN-only repo; avoid for untrusted PRs. |
| **Option B: Docker-in-Docker (`docker:dind`)** | Run a dedicated `docker:dind` sidecar container and point `forgejo-runner` at it via `DOCKER_HOST`. | Isolates CI job containers from the NAS's other containers and volumes. | Requires `privileged: true` on the `dind` container, uses extra RAM/disk, and keeps its own separate image cache. |

---

## 4. Prepare the Runner Folder on Synology

SSH into your Synology NAS (or use File Station) and create a persistent folder for the runner configuration:

```bash
mkdir -p /volume1/docker/forgejo-runner/data
cd /volume1/docker/forgejo-runner
```

Create `config.yml` in `/volume1/docker/forgejo-runner/` so the runner advertises the `docker` label used by `.forgejo/workflows/build.yml`:

```yaml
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

> **Note:** Even though the default label image is `node:20-bookworm`, the workflow overrides it with `container: image: espressif/idf:v5.5.2`.

---

## 5. Option A: Docker Compose with Host Docker Socket (Simpler)

Create `/volume1/docker/forgejo-runner/docker-compose.yml`:

```yaml
services:
  forgejo-runner:
    image: code.forgejo.org/forgejo/runner:6
    container_name: forgejo-runner
    restart: unless-stopped
    volumes:
      - /volume1/docker/forgejo-runner/data:/data
      - /volume1/docker/forgejo-runner/config.yml:/config.yml:ro
      - /var/run/docker.sock:/var/run/docker.sock
    command: ["forgejo-runner", "daemon", "--config", "/config.yml"]
```

Register the runner once before starting the daemon (replace placeholders):

```bash
docker run --rm \
  -v /volume1/docker/forgejo-runner/data:/data \
  code.forgejo.org/forgejo/runner:6 \
  forgejo-runner register --no-interactive \
  --instance "http://<FORGEJO_IP>:3000" \
  --token "<REGISTRATION_TOKEN>" \
  --name "<RUNNER_NAME>" \
  --labels "docker:docker://node:20-bookworm"
```

Then start the stack via **Container Manager -> Project -> Create** (pointing at `/volume1/docker/forgejo-runner`) or from SSH:

```bash
docker compose -f /volume1/docker/forgejo-runner/docker-compose.yml up -d
```

---

## 6. Option B: Docker Compose with Docker-in-Docker (`dind`)

If you prefer isolating CI containers from the NAS's main Docker daemon, use this `docker-compose.yml` instead:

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
    image: code.forgejo.org/forgejo/runner:6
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

Register the runner using the same `docker run --rm ... forgejo-runner register` command from Section 5, then start both services with `docker compose up -d` (or Container Manager).

---

## 7. Verify the Runner and First Workflow Run

1. In Forgejo -> **Settings -> Actions -> Runners** (or Site Administration -> Actions -> Runners), confirm your runner appears as **Idle** (green).
2. Push a commit or open/re-open a pull request on this repository.
3. Open the repository's **Actions** tab and watch **Build and Host Tests**:
   - The first run will take a few minutes while Docker pulls `espressif/idf:v5.5.2`.
   - Subsequent runs reuse the cached image and should finish quickly.
   - Confirm both **Run host unit tests** and **Build firmware for esp32c6** pass.
