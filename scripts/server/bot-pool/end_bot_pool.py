#!/usr/bin/env python3
"""The END bot pool: rooms against the computer, always open in the online lobby (docs/HOWTO/END-BOT-POOL.md).

For every room of the configuration ("1v1-hard", "2v2-medium", "ffa-easy": the game's -botRoom, Common/LanTest.h)
there is always exactly one OPEN room: a headless END process that hosts it as a dedicated host and waits for a
person. When the person's game starts (the game's "LAN_TEST map name=" line), that process plays it to the end (one
side won, or no person is left in the game: the host ends it then) and the pool opens a new room of the same kind at
once. A game still running after game_max_hours is ended by the pool, a backstop against a game that never ends. Games in progress are capped (max_games): at the cap the open
rooms are closed, so nobody can start one more game, and they open again when a game ends.

Every process signs in as a bot account of its own: a folder under accounts/ with the account's
EndOnlineSignIn.json (end-server's "bot create" writes it; the refresh token rotates on every sign-in, so two
processes never share a folder). The process gets that folder as -userDataDir. An account whose process fails at
once three times running rests for 30 minutes; one without a usable stored sign-in rests until its file changes.

The runtime is <runtime>/run-end-bot.sh (scripts/server/bot-pool/make-bot-runtime-linux.sh). "runtime" may be a
symlink (runtime/current): when it points to a new build, the open rooms of the old build are closed and opened
again with the new one; games in progress go on with the build they started with. So a release is deployed by
unpacking it and moving the symlink, without a restart (see deploy-bot-runtime.sh).

  end_bot_pool.py <pool.json>            run until SIGTERM (systemd: end-bot-pool.service); SIGHUP reloads the file
  end_bot_pool.py <pool.json> --check    print the plan (rooms, accounts, command) and exit

pool.json (see pool.example.json):
  runtime           folder with run-end-bot.sh (a symlink to the current build is followed at every start)
  zero_hour_data    the Zero Hour data folder (CNC_GENERALS_ZH_PATH), generals_data the Generals one (CNC_GENERALS_PATH)
  accounts          folder of bot account folders (each with EndOnlineSignIn.json)
  logs              folder for the processes' logs (kept log_days days, default 7) and status.json
  rooms             the rooms, e.g. ["1v1-easy", "1v1-medium", "1v1-hard", "2v2-medium", "ffa-medium"]
  max_games         games in progress at most (default 6)
  map               -lanTestMap (default: none, the game's Hormuz map)
  maps              a folder of extra maps linked as every account's Maps folder (default: none)
  server            -onlineServer (default: none, the game's own server)
  nice              the processes' nice level (default 19)
  room_max_hours    an open room nobody joined is opened again after this long (default 6): a fresh sign-in keeps
                    the account's session alive (a session ends 30 days after its last refresh) and the relay's view
                    of the bot current
  game_max_hours    a game in progress longer than this is ended (default 3; 0: no limit). The host itself ends a
                    game once no person is left in it; this is the backstop if that ever fails
  extra_arguments   more game arguments (default: none)
Standard library only (Python 3.8+).
"""
import json
import os
import signal
import subprocess
import sys
import time

SIGN_IN_FILE = "EndOnlineSignIn.json"
OPEN_LINE = "LAN_TEST hosting "
GAME_LINE = "LAN_TEST map name="
NO_SIGN_IN_LINE = "LAN_TEST error: no stored sign-in"
QUICK_FAILURE_SECONDS = 120
FAILURES_BEFORE_REST = 3
REST_SECONDS = 1800
STOP_SECONDS = 10


def log(message):
    print(time.strftime("%Y-%m-%d %H:%M:%S ") + message, flush=True)


class PoolSettings:
    """pool.json, checked."""

    VALID_MODES = ("1v1", "2v2", "ffa")
    VALID_DIFFICULTIES = ("easy", "medium", "hard")

    def __init__(self, path):
        with open(path, encoding="utf-8") as file:
            values = json.load(file)
        self.runtime = values["runtime"]
        self.zero_hour_data = values["zero_hour_data"]
        self.generals_data = values["generals_data"]
        self.accounts = values["accounts"]
        self.logs = values["logs"]
        self.rooms = list(values.get("rooms", ["1v1-easy", "1v1-medium", "1v1-hard", "2v2-medium", "ffa-medium"]))
        self.max_games = int(values.get("max_games", 6))
        self.map = values.get("map", "")
        self.maps = values.get("maps", "")
        self.server = values.get("server", "")
        self.nice = int(values.get("nice", 19))
        self.log_days = float(values.get("log_days", 7))
        self.extra_arguments = list(values.get("extra_arguments", []))
        self.room_max_hours = float(values.get("room_max_hours", 6))
        self.game_max_hours = float(values.get("game_max_hours", 3))
        for room in self.rooms:
            if not self.is_valid_room(room):
                raise ValueError("not a room: %r (1v1, 2v2 or ffa, a dash, easy, medium or hard)" % room)
        if len(set(self.rooms)) != len(self.rooms):
            raise ValueError("a room is named twice in rooms")
        if self.max_games < 0:
            raise ValueError("max_games must be 0 or more")
        if self.game_max_hours < 0:
            raise ValueError("game_max_hours must be 0 (no limit) or more")

    def is_valid_room(self, room):
        mode, _, difficulty = room.lower().partition("-")
        return mode in self.VALID_MODES and difficulty in self.VALID_DIFFICULTIES


class BotProcess:
    """One END process: a room waiting for a person ("open") or a game in progress ("game")."""

    def __init__(self, room, account, runtime, process, log_path, started_at):
        self.room = room
        self.account = account
        self.runtime = runtime
        self.process = process
        self.log_path = log_path
        self.started_at = started_at
        self.state = "starting"
        self.no_sign_in = False
        self.read_offset = 0
        self.pending_text = ""
        self.stopping = False
        self.stop_requested_at = 0.0
        self.counted = False  # its game is counted in games_started
        self.game_started_at = None  # when the pool saw its game start

    def read_new_lines(self):
        """The state from the log's new lines."""
        try:
            with open(self.log_path, "rb") as file:
                file.seek(self.read_offset)
                data = file.read()
        except OSError:
            return
        self.read_offset += len(data)
        text = self.pending_text + data.decode("utf-8", "replace")
        lines = text.split("\n")
        self.pending_text = lines.pop()
        for line in lines:
            if line.startswith(OPEN_LINE) and self.state == "starting":
                self.state = "open"
            elif line.startswith(GAME_LINE):
                self.state = "game"
            elif line.startswith(NO_SIGN_IN_LINE):
                self.no_sign_in = True

    def is_waiting(self):
        """A room nobody plays in yet (starting or open)."""
        return self.state in ("starting", "open")


class AccountRest:
    """Why an account does not host for now."""

    def __init__(self):
        self.failures = 0
        self.until = 0.0
        self.sign_in_mtime = None  # set: resting until the sign-in file changes


class BotPool:
    def __init__(self, settings_path, clock=time.time):
        self.settings_path = settings_path
        self.settings = PoolSettings(settings_path)
        self.clock = clock
        self.processes = []
        self.rests = {}
        self.stopping = False
        self.reload_requested = False
        self.last_log_cleanup = 0.0
        self.games_started = 0
        self.games_finished = 0
        self.games_ended_at_limit = 0
        self.no_account_logged = False
        self.started_processes = 0

    # The accounts --------------------------------------------------------------------------------------------------

    def account_names(self):
        try:
            names = sorted(os.listdir(self.settings.accounts))
        except OSError:
            return []
        return [name for name in names if os.path.isfile(os.path.join(self.settings.accounts, name, SIGN_IN_FILE))]

    def sign_in_mtime(self, account):
        try:
            return os.stat(os.path.join(self.settings.accounts, account, SIGN_IN_FILE)).st_mtime
        except OSError:
            return None

    def is_resting(self, account, now):
        rest = self.rests.get(account)
        if rest is None:
            return False
        if rest.sign_in_mtime is not None:
            if self.sign_in_mtime(account) != rest.sign_in_mtime:
                log("account %s: its sign-in file changed, it hosts again" % account)
                del self.rests[account]
                return False
            return True
        return now < rest.until

    def free_account(self, now):
        busy = {process.account for process in self.processes}
        for account in self.account_names():
            if account not in busy and not self.is_resting(account, now):
                return account
        return None

    # The runtime ---------------------------------------------------------------------------------------------------

    def current_runtime(self):
        return os.path.realpath(self.settings.runtime)

    def command(self, room, account, runtime):
        user_data = os.path.join(self.settings.accounts, account)
        arguments = ["nice", "-n", str(self.settings.nice), os.path.join(runtime, "run-end-bot.sh"),
                     "-headless", "-noaudio", "-userDataDir", user_data, "-botRoom", room, "-lanTestCRCInterval", "1000"]
        if self.settings.map:
            arguments += ["-lanTestMap", self.settings.map]
        if self.settings.server:
            arguments += ["-onlineServer", self.settings.server]
        return arguments + self.settings.extra_arguments

    # Starting and stopping -----------------------------------------------------------------------------------------

    def start(self, room, account, now):
        runtime = self.current_runtime()
        user_data = os.path.join(self.settings.accounts, account)
        if self.settings.maps:
            maps_link = os.path.join(user_data, "Maps")
            if not os.path.lexists(maps_link):
                os.symlink(self.settings.maps, maps_link)
        os.makedirs(self.settings.logs, exist_ok=True)
        # A name of its own even for two starts of one room and account in one second.
        self.started_processes += 1
        log_path = os.path.join(self.settings.logs, "%s-%s-%s-%d.log" % (time.strftime("%Y%m%d-%H%M%S", time.localtime(now)), room, account,
                                                                          self.started_processes))
        environment = dict(os.environ)
        environment.update({"CNC_GENERALS_ZH_PATH": self.settings.zero_hour_data, "CNC_GENERALS_PATH": self.settings.generals_data,
                            "HOME": user_data, "END_BOT_WORK": os.path.join(user_data, "work")})
        with open(log_path, "wb") as log_file:
            process = subprocess.Popen(self.command(room, account, runtime), stdin=subprocess.DEVNULL, stdout=log_file,
                                       stderr=subprocess.STDOUT, env=environment, cwd=user_data, start_new_session=True)
        bot = BotProcess(room, account, runtime, process, log_path, now)
        self.processes.append(bot)
        log("room %s: opened by account %s (pid %d, %s, log %s)" % (room, account, process.pid, os.path.basename(runtime), log_path))
        return bot

    def stop(self, bot, reason):
        if bot.stopping:
            return
        bot.stopping = True
        log("room %s: closing (account %s, pid %d): %s" % (bot.room, bot.account, bot.process.pid, reason))
        try:
            os.killpg(bot.process.pid, signal.SIGTERM)
        except OSError:
            pass
        bot.stop_requested_at = self.clock()

    def kill_late_stops(self, now):
        for bot in self.processes:
            if bot.stopping and bot.process.poll() is None and now - bot.stop_requested_at > STOP_SECONDS:
                try:
                    os.killpg(bot.process.pid, signal.SIGKILL)
                except OSError:
                    pass

    # The loop ------------------------------------------------------------------------------------------------------

    def reap(self, now):
        for bot in list(self.processes):
            bot.read_new_lines()
            code = bot.process.poll()
            if code is None:
                continue
            bot.read_new_lines()
            self.processes.remove(bot)
            lifetime = now - bot.started_at
            if bot.state == "game":
                self.games_finished += 1
            log("room %s: process of account %s ended (exit %d after %d s, %s)" % (bot.room, bot.account, code, lifetime, bot.state))
            if bot.stopping:
                continue
            rest = self.rests.setdefault(bot.account, AccountRest())
            if bot.no_sign_in:
                rest.sign_in_mtime = self.sign_in_mtime(bot.account)
                log("account %s: no usable stored sign-in; it rests until %s changes (end-server bot create)" % (bot.account, SIGN_IN_FILE))
            elif code != 0 and lifetime < QUICK_FAILURE_SECONDS and bot.state != "game":
                rest.failures += 1
                if rest.failures >= FAILURES_BEFORE_REST:
                    rest.until = now + REST_SECONDS
                    rest.failures = 0
                    log("account %s: failed %d times at once; it rests %d minutes (log %s)"
                        % (bot.account, FAILURES_BEFORE_REST, REST_SECONDS // 60, bot.log_path))
            else:
                rest.failures = 0

    def step(self):
        """One pass: reap, close what must close, open what is missing. Returns the status."""
        now = self.clock()
        if self.reload_requested:
            self.reload_requested = False
            try:
                self.settings = PoolSettings(self.settings_path)
                log("reloaded %s: rooms %s, max_games %d" % (self.settings_path, ",".join(self.settings.rooms), self.settings.max_games))
            except (OSError, ValueError, KeyError) as error:
                log("reload failed, the old settings stay: %s" % error)
        self.reap(now)
        for bot in self.processes:
            if bot.state == "game" and not bot.counted:
                bot.counted = True
                bot.game_started_at = now
                self.games_started += 1
                log("room %s: a game started (account %s); a new room opens" % (bot.room, bot.account))
            elif (bot.state == "game" and not bot.stopping and self.settings.game_max_hours > 0
                  and now - bot.game_started_at > self.settings.game_max_hours * 3600):
                self.games_ended_at_limit += 1
                self.stop(bot, "its game ran longer than %g hours (game_max_hours)" % self.settings.game_max_hours)
        self.kill_late_stops(now)
        games = sum(1 for bot in self.processes if bot.state == "game")
        at_cap = games >= self.settings.max_games
        runtime = self.current_runtime()
        for bot in self.processes:
            if not bot.is_waiting() or bot.stopping:
                continue
            if bot.room not in self.settings.rooms:
                self.stop(bot, "the room is no longer configured")
            elif at_cap:
                self.stop(bot, "%d games in progress, the most allowed" % games)
            elif bot.runtime != runtime:
                self.stop(bot, "a new build: %s" % os.path.basename(runtime))
            elif now - bot.started_at > self.settings.room_max_hours * 3600:
                self.stop(bot, "open for %.1f hours, opened again with a fresh sign-in" % self.settings.room_max_hours)
        if not at_cap and not self.stopping:
            for room in self.settings.rooms:
                waiting = [bot for bot in self.processes if bot.room == room and bot.is_waiting() and not bot.stopping]
                # One open room per kind: a second one (a closing one counts as gone) is closed.
                for extra in waiting[1:]:
                    self.stop(extra, "a second open room of its kind")
                if waiting:
                    continue
                account = self.free_account(now)
                if account is None:
                    if not self.no_account_logged:
                        log("room %s: no free bot account (add accounts under %s)" % (room, self.settings.accounts))
                        self.no_account_logged = True
                    continue
                self.no_account_logged = False
                self.start(room, account, now)
        if now - self.last_log_cleanup > 3600:
            self.last_log_cleanup = now
            self.remove_old_logs(now)
        return self.write_status(now, games, at_cap)

    def remove_old_logs(self, now):
        active = {bot.log_path for bot in self.processes}
        try:
            names = os.listdir(self.settings.logs)
        except OSError:
            return
        for name in names:
            path = os.path.join(self.settings.logs, name)
            if name.endswith(".log") and path not in active:
                try:
                    if now - os.stat(path).st_mtime > self.settings.log_days * 86400:
                        os.remove(path)
                except OSError:
                    pass

    def write_status(self, now, games, at_cap):
        status = {
            "time": time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(now)),
            "runtime": os.path.basename(self.current_runtime()),
            "games_in_progress": games,
            "max_games": self.settings.max_games,
            "at_cap": at_cap,
            "games_started": self.games_started,
            "games_finished": self.games_finished,
            "games_ended_at_limit": self.games_ended_at_limit,
            "processes": [{"room": bot.room, "account": bot.account, "pid": bot.process.pid, "state": bot.state,
                           "seconds": int(now - bot.started_at),
                           "game_seconds": int(now - bot.game_started_at) if bot.game_started_at is not None else 0, "build": os.path.basename(bot.runtime), "log": bot.log_path}
                          for bot in self.processes],
            "resting_accounts": sorted(account for account in self.rests if self.is_resting(account, now)),
        }
        try:
            os.makedirs(self.settings.logs, exist_ok=True)
            temporary = os.path.join(self.settings.logs, "status.json.tmp")
            with open(temporary, "w", encoding="utf-8") as file:
                json.dump(status, file, indent=2)
            os.replace(temporary, os.path.join(self.settings.logs, "status.json"))
        except OSError:
            pass
        return status

    def stop_all(self):
        self.stopping = True
        for bot in self.processes:
            self.stop(bot, "the pool stops")
        deadline = self.clock() + STOP_SECONDS
        while any(bot.process.poll() is None for bot in self.processes) and self.clock() < deadline:
            time.sleep(0.2)
        for bot in self.processes:
            if bot.process.poll() is None:
                try:
                    os.killpg(bot.process.pid, signal.SIGKILL)
                except OSError:
                    pass
                bot.process.wait()

    def run(self, interval=2.0):
        def request_stop(signal_number, frame):
            self.stopping = True

        def request_reload(signal_number, frame):
            self.reload_requested = True

        signal.signal(signal.SIGTERM, request_stop)
        signal.signal(signal.SIGINT, request_stop)
        signal.signal(signal.SIGHUP, request_reload)
        log("the pool starts: rooms %s, max_games %d, runtime %s, %d accounts"
            % (",".join(self.settings.rooms), self.settings.max_games, self.current_runtime(), len(self.account_names())))
        while not self.stopping:
            self.step()
            time.sleep(interval)
        self.stop_all()
        log("the pool stopped")


def main(arguments):
    if len(arguments) < 2 or arguments[1] in ("-h", "--help"):
        print(__doc__)
        return 2
    pool = BotPool(arguments[1])
    if "--check" in arguments[2:]:
        settings = pool.settings
        print("rooms: %s (one open room each), max_games: %d" % (", ".join(settings.rooms), settings.max_games))
        accounts = pool.account_names()
        print("accounts: %d (%s); needed: %d (rooms + max_games)" % (len(accounts), ", ".join(accounts), len(settings.rooms) + settings.max_games))
        print("runtime: %s -> %s (run-end-bot.sh %s)" % (settings.runtime, pool.current_runtime(),
              "found" if os.access(os.path.join(pool.current_runtime(), "run-end-bot.sh"), os.X_OK) else "MISSING"))
        for name, path in (("zero_hour_data", settings.zero_hour_data), ("generals_data", settings.generals_data)):
            print("%s: %s (%s)" % (name, path, "found" if os.path.isdir(path) else "MISSING"))
        if accounts:
            print("command: %s" % " ".join(pool.command(settings.rooms[0], accounts[0], pool.current_runtime())))
        return 0
    pool.run()
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
