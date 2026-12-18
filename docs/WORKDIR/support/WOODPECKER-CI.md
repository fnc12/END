# END's own CI: Woodpecker on ci.endrts.com

Woodpecker builds and tests END on our own machines. Since 11/12/2026 it is the only CI for Linux and macOS: GitHub
Actions runs Windows jobs only (the owner's decision; later signed Windows builds), and every Linux and macOS check
that existed only on GitHub moved here. Each platform is one workflow in `.woodpecker/`, and GitHub shows each one's result as a status check
`ci/woodpecker/<event>/<workflow>` (`push` / `pull_request` / `manual`; `linux`, `macos`, `windows`).

| Workflow | Machine | Agent | On every push to master or dev and every manual run | Pushes to master or dev and manual runs (game data) |
|----------|---------|-------|------------------------------------------|------------------------------------------------|
| `linux` | casablanca | docker backend, `platform=linux` | unit tests, editor core, Linux editor client (build + ctest), game build (`linux64-deploy`) | END test maps, replays, campaign smoke test, the Linux editor's UI check (Xvfb), handover (results + runtime copy) |
| `linux-network` | casablanca | local backend, `platform=linux-host` | - | after `linux`: LAN games, online games through the END relay, campaign missions without stalls |
| `compare` | casablanca | local backend, `platform=linux-host` | - | after `linux` and `macos`: the replays' and campaign missions' CRCs and name key tables equal on Linux, macOS and Windows |
| `macos` | the owner's Mac | local backend, `platform=darwin` | unit tests, the scripts' tests (website, release packaging, editor icons), editor core, editor macOS client build, game build (`macos-vulkan`) + bundle | END test maps, replays, shipyard and Hormuz map tests, release package check, campaign smoke test, results to casablanca |
| `windows` | gaming PC | local backend, `platform=windows` | unit tests, editor core (x64), game build (`win32-vcpkg`, x86) | END test maps, replays, campaign smoke test |

Since END 0.1.5 (16/12/2026) the workflows run by themselves only on pushes to `master` and `dev` (merged pull
requests and releases); there is no `pull_request` event in any workflow. A pull request's CI is a manual run on its
branch ("Run pipeline" in the repository's page, or the API), which only people with push access can start
(docs/HOWTO/END-RELEASE.md, "Branches and pull requests"). The repository setting "require approval: forks" stays on
as a second lock: should a pull request event ever come back, a fork's pull request still waits for the owner's
approval; approve only after reading the change, since an approved pull request runs on our machines. The Windows leg of the comparison is the artifact
`replay-results-windows-x86` of GitHub's Windows replay job for the same commit (`compare.yaml` waits up to an hour for
it; the Woodpecker windows workflow cannot hand results to casablanca yet: its agent runs as SYSTEM on the PC without an
SSH key). Without it, Linux and macOS are compared and the log says so.

No clone step: every workflow keeps a checkout of its own on its machine (`git fetch` + `git checkout --force` +
`git clean -ffd`, ignored files kept), so the build trees under `build/` are reused and builds are incremental.
`GeneralsReplays/` (fbraz3/GeneralsXReplays at the ref the GitHub workflow pins) is cloned inside that checkout.
Game data is never copied into the repository or out of the machine; logs stay on the machine.

## Server (VPS, `ssh generals`, user fnc)

- Woodpecker v3.20.1, systemd user unit `woodpecker-server`, config `~/woodpecker/server.env` (mode 600: it holds
  the agent secret and the gRPC secret; never print it), SQLite database in `~/woodpecker/data/`.
- Caddy (`/etc/caddy/Caddyfile`, block `ci.endrts.com`): HTTP to 127.0.0.1:8000, gRPC (`Content-Type
  application/grpc*`) to h2c 127.0.0.1:9000. Agents connect to `ci.endrts.com:443` with `WOODPECKER_GRPC_SECURE=true`.
- `WOODPECKER_MAX_PIPELINE_TIMEOUT=300`; the repository's timeout is 240 minutes.
- The repository setting "Cancel previous pipelines" is on for `push` (since 18/12/2026; API field
  `cancel_previous_pipeline_events: ["push"]`): a push cancels the pending and running push pipelines of the same
  branch, so the queue holds only the newest `dev` commit (a pipeline takes 2-4 hours, every merge used to queue one
  more). Only the same branch: a push to `dev` never cancels a `master` pipeline. `master` gets pushes only from
  releases, one at a time, so its pipeline always runs; should two `master` pushes ever come together, only the newer
  one runs. `manual` runs (a pull request's CI) and tags are never cancelled. Check:
  `curl -s https://ci.endrts.com/api/repos/lookup/fnc12/END | grep -o '"cancel_previous_pipeline_events":[^]]*]'`.
- Agents authenticate with the shared `WOODPECKER_AGENT_SECRET`. It moves to a machine only through a pipe into a
  mode 600 file, never on a command line or in chat:
  ```bash
  ssh generals 'grep "^WOODPECKER_AGENT_SECRET=" ~/woodpecker/server.env' | ssh <machine> 'umask 077; cat > <file>'
  ```

## casablanca (Linux, always on)

- Everything in `/mnt/data/ci/woodpecker/` (root `/` is full): `bin/woodpecker-agent` (v3.20.1, checked against the
  release's `checksums.txt`), `etc/agent.env`, `etc/agent-secret.env` (600), `work/` (mounted into every step as
  `/ci`: the checkout `END/`, Woodpecker's own `vcpkg/`, `vcpkg-cache/`, `vcpkg-downloads/`, `tmp/`).
- systemd user unit `woodpecker-agent` (linger on), Nice=19, idle I/O. `systemctl --user status|restart woodpecker-agent`,
  `journalctl --user -u woodpecker-agent`.
- Docker limits for every step container: `WOODPECKER_BACKEND_DOCKER_LIMIT_MEM` / `_MEM_SWAP` 16 GB, `_CPU_QUOTA`
  400000 (4 CPUs), `_CPU_SHARES` 256. The game data is mounted read-only at `/data/GeneralsZH` and `/data/Generals`
  (`WOODPECKER_BACKEND_DOCKER_VOLUMES`), so pipelines need no "trusted" repository setting.
- The first step waits (up to 30 minutes) until `MemAvailable` is at least 20 GB: casablanca also runs the owner's
  services. The steps run as root in the containers; the last step gives `/ci` back to uid 1000.
- A second agent, the local backend (steps on the host as eugene, label `platform=linux-host`), for the tests that
  start Docker containers and a relay server of their own (`linux-network.yaml`) and for `compare.yaml`:
  `etc/agent-host.env` (+ the same `agent-secret.env`), `etc/agent-host.conf` (its id), systemd user unit
  `woodpecker-agent-host` (Nice=19, idle I/O), `host-work/` (its checkout `END/`, `results/` from the Mac, `compare/`),
  `host-tmp/`. The linux workflow's `handover` step leaves `work/results/<commit>/linux-x64` and a copy of the game
  runtime and end-editor-cli in `work/snapshots/<pipeline>` (so the next pipeline's build cannot change them under the
  running games); `linux-network` deletes its copy at the end, anything older than a week goes.
- Images: `generalsx/linux-builder:latest` (`resources/dockerbuild/Dockerfile.linux`) and `end/editor-linux:24.04`
  (`Editor/linux/Dockerfile`), the machine's own (built by the GitHub jobs or by hand; not pulled).

## The owner's Mac (macOS arm64, online when the laptop is on)

- Everything in `~/woodpecker-agent/`: `bin/woodpecker-agent`, `bin/run-agent.sh` (loads `etc/agent.env` and
  `etc/agent-secret.env`, then `exec nice -n 19 woodpecker-agent`), `work/` (the checkout `END/` and the bundled
  `app/`), `tmp/`, `logs/agent.log`.
- LaunchAgent `~/Library/LaunchAgents/studio.fnc.woodpecker-agent.plist` (Nice 19, LowPriorityIO, KeepAlive).
  Stop: `launchctl bootout gui/$(id -u)/studio.fnc.woodpecker-agent`; start: `launchctl bootstrap gui/$(id -u)
  ~/Library/LaunchAgents/studio.fnc.woodpecker-agent.plist`.
- Quiet: one workflow at a time, `CMAKE_BUILD_PARALLEL_LEVEL=4`, the first step waits while another build (ninja,
  xcodebuild, `cmake --build`) runs, the game only headless with `-noaudio`, the editor's UI checks never run here,
  and the last step kills any process left from the run. Game data is read in place from `~/GeneralsX` (never written).
- vcpkg: the same root and binary cache as the GitHub runner (`GENERALSX_VCPKG_ROOT`, `~/.cache/vcpkg/archives`).

## Gaming PC (Windows, online when the owner turns it on)

Installed 11/12/2026 from `scripts/ci/woodpecker/windows/`:

- `install-agent.ps1` puts the agent (v3.20.1, checksum checked) in `D:\ci\woodpecker\`, writes `etc\agent.env`
  (game data and vcpkg paths from the GitHub runner's `.env`, `CMAKE_BUILD_PARALLEL_LEVEL=2`, the build tree in the
  short path `D:\ci\wpb`) and registers the scheduled task "END Woodpecker agent" (at boot, as SYSTEM).
- `agent-watchdog.ps1` (what the task runs) starts the agent at idle CPU, low I/O and very low memory priority (the
  jobs inherit it) and starts it again if it dies. It does not stop the agent while the owner plays (his decision,
  11/12/2026: CI matters more than a game in progress); priority and 2 build jobs keep CI out of his way. The CI's test
  games run headless from the build tree under `D:\ci\`, never from his game folder.

Install or update (the SSH session is not elevated, so the installer runs once as a SYSTEM task; running it again
stops the watchdog and the agent first):

```bash
ssh gaming-pc 'powershell -NoProfile -Command "New-Item -ItemType Directory -Force D:\ci\woodpecker\etc | Out-Null"'
ssh generals 'grep "^WOODPECKER_AGENT_SECRET=" ~/woodpecker/server.env' \
  | ssh gaming-pc 'powershell -NoProfile -Command "$input | Set-Content -Encoding ASCII D:\ci\woodpecker\etc\agent-secret.env"'
# a checkout of END on the PC (any up-to-date one, e.g. D:\ci\woodpecker\setup\END), then, elevated:
ssh gaming-pc 'schtasks /create /tn EndWoodpeckerInstall /sc once /st 00:00 /ru SYSTEM /rl HIGHEST /f /tr "powershell -NoProfile -ExecutionPolicy Bypass -Command \"& D:\ci\woodpecker\setup\END\scripts\ci\woodpecker\windows\install-agent.ps1 *> D:\ci\woodpecker\install.log\""'
ssh gaming-pc 'schtasks /run /tn EndWoodpeckerInstall'
ssh gaming-pc 'type D:\ci\woodpecker\install.log & schtasks /delete /tn EndWoodpeckerInstall /f'
```

Then the queued `windows` workflows start. The workflow's first step waits while the GitHub runner's job or another
build runs. Check `D:\ci\woodpecker\logs\watchdog.log` and `agent.log`, and that
the agent shows up in the server's agent list with `platform=windows`.
