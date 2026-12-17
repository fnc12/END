#!/usr/bin/env python3
"""List and cancel CI pipelines of fnc12/END that nobody needs any more.

Woodpecker's auto-cancel is off on purpose (every push is checked). An agent that
knows one of its pipelines is pointless (it pushed a newer commit to the same branch,
or the pipeline is for an intermediate merge followed at once by another push)
cancels it with this script.

    cancel_pipelines.py                          list running/pending Woodpecker pipelines
    cancel_pipelines.py --cancel 57 58           cancel these Woodpecker pipelines
    cancel_pipelines.py --superseded-on BRANCH   cancel all but the newest on BRANCH
    cancel_pipelines.py --superseded-on pull/12  the same for the pull request #12
    cancel_pipelines.py --github ...             the same for GitHub Actions runs (via gh);
                                                 --cancel takes run ids, "superseded" is per workflow

Safety: master and dev are protected (dev gets every merged pull request, master the
releases). The pipelines (runs) of their newest commits are never cancelled. A pipeline of
a protected branch is cancelled only with --force-protected (old name --force-master) and
only when a newer pipeline of that branch (for GitHub: a newer run of the same workflow)
exists. --dry-run shows what would happen.

Woodpecker access: the API token stays on the CI server. The script asks over
`ssh generals` (END_WOODPECKER_SSH to change) and curl there reads ~/woodpecker/.api-token
itself; the token is never printed nor copied to this machine.
"""

import argparse
import json
import os
import re
import subprocess
import sys
import time
from datetime import datetime

REPOSITORY = "fnc12/END"
PROTECTED_BRANCHES = ("master", "dev")
WOODPECKER_SSH_HOST = "generals"
WOODPECKER_LOCAL_API = "http://127.0.0.1:8000/api"
WOODPECKER_TOKEN_FILE = "~/woodpecker/.api-token"
WOODPECKER_ACTIVE = ("pending", "running", "blocked")
GITHUB_ACTIVE = ("queued", "in_progress", "waiting", "pending", "requested")


def fail(message):
    print(f"error: {message}", file=sys.stderr)
    sys.exit(2)


def formatAge(seconds):
    seconds = max(0, int(seconds))
    if seconds < 3600:
        return f"{seconds // 60}m"
    if seconds < 86400:
        return f"{seconds // 3600}h{seconds % 3600 // 60:02d}m"
    return f"{seconds // 86400}d{seconds % 86400 // 3600}h"


def firstLine(text, width=60):
    line = (text or "").splitlines()[0] if text else ""
    return line if len(line) <= width else line[: width - 1] + "~"


def branchHeadSha(branch):
    result = subprocess.run(
        ["gh", "api", f"repos/{REPOSITORY}/commits/{branch}", "--jq", ".sha"],
        capture_output=True,
        text=True,
    )
    sha = result.stdout.strip()
    return sha if result.returncode == 0 and len(sha) == 40 else None


def headMark(heads, sha):
    names = [branch for branch, head in heads.items() if head == sha]
    return f"  <- {'/'.join(names)} head" if names else ""


class WoodpeckerClient:
    """Calls the Woodpecker API on the CI server's loopback over ssh."""

    def __init__(self, sshHost):
        self.sshHost = sshHost
        self.repositoryId = None

    def request(self, method, path):
        if method not in ("GET", "POST"):
            fail(f"unexpected method {method}")
        if not re.fullmatch(r"[A-Za-z0-9/_.?=&-]+", path):
            fail(f"unexpected characters in API path {path!r}")
        # printf is a shell builtin: the token is not in any process's arguments.
        remote = (
            f"printf 'Authorization: Bearer %s\\n' \"$(cat {WOODPECKER_TOKEN_FILE})\" | "
            f"curl -sS -X {method} -H @- -w '\\n%{{http_code}}' '{WOODPECKER_LOCAL_API}{path}'"
        )
        result = subprocess.run(
            ["ssh", "-o", "BatchMode=yes", self.sshHost, remote],
            capture_output=True,
            text=True,
        )
        if result.returncode != 0:
            fail(f"ssh {self.sshHost} failed: {result.stderr.strip()}")
        body, _, status = result.stdout.rpartition("\n")
        return int(status or 0), body

    def requestJson(self, path):
        status, body = self.request("GET", path)
        if status != 200:
            fail(f"GET {path}: HTTP {status}")
        return json.loads(body)

    def repository(self):
        if self.repositoryId is None:
            self.repositoryId = self.requestJson(f"/repos/lookup/{REPOSITORY}")["id"]
        return self.repositoryId

    def pipelines(self, pages=3):
        result = []
        for page in range(1, pages + 1):
            batch = self.requestJson(f"/repos/{self.repository()}/pipelines?per_page=50&page={page}")
            result.extend(batch)
            if len(batch) < 50:
                break
        return result

    def cancel(self, number):
        status, body = self.request("POST", f"/repos/{self.repository()}/pipelines/{int(number)}/cancel")
        return status in (200, 204), f"HTTP {status} {body.strip()[:200]}"


def woodpeckerKey(pipeline):
    """The line of work a pipeline belongs to: a branch, or a pull request."""
    if pipeline["event"] == "pull_request":
        return "pull/" + pipeline["ref"].split("/")[2]
    return pipeline["branch"]


def protectedBranchOf(pipeline):
    """master or dev for a push or manual pipeline on it, else None."""
    if pipeline["event"] != "pull_request" and pipeline["branch"] in PROTECTED_BRANCHES:
        return pipeline["branch"]
    return None


class WoodpeckerMode:
    def __init__(self, arguments):
        self.arguments = arguments
        self.client = WoodpeckerClient(arguments.ssh_host)
        self.all = self.client.pipelines()
        self.byNumber = {pipeline["number"]: pipeline for pipeline in self.all}
        self.heads = {}
        for branch in PROTECTED_BRANCHES:
            head = branchHeadSha(branch)
            if head is None:
                line = [pipeline for pipeline in self.all if protectedBranchOf(pipeline) == branch]
                head = max(line, key=lambda pipeline: pipeline["number"])["commit"] if line else ""
                print(f"warning: {branch}'s head not known from GitHub, using its newest pipeline's {head[:9]}")
            self.heads[branch] = head

    def active(self):
        return [pipeline for pipeline in self.all if pipeline["status"] in WOODPECKER_ACTIVE]

    def describe(self, pipeline):
        now = time.time()
        created = pipeline.get("created") or now
        started = pipeline.get("started") or 0
        age = formatAge(now - created) + (f" (running {formatAge(now - started)})" if started else "")
        newest = headMark(self.heads, pipeline["commit"])
        return (
            f"#{pipeline['number']:<5} {pipeline['status']:<8} {pipeline['event']:<12} "
            f"{woodpeckerKey(pipeline):<20} {pipeline['commit'][:9]}  {age:<20} "
            f"{pipeline.get('author', '')}: {firstLine(pipeline.get('message'))}{newest}"
        )

    def list(self):
        active = self.active()
        if not active:
            print("No running or pending Woodpecker pipelines.")
        for pipeline in sorted(active, key=lambda pipeline: pipeline["number"]):
            print(self.describe(pipeline))

    def refusal(self, pipeline):
        """Why this pipeline must not be cancelled, or None."""
        if pipeline["status"] not in WOODPECKER_ACTIVE:
            return f"it is {pipeline['status']}, not running or pending"
        for branch, head in self.heads.items():
            if head and pipeline["commit"] == head:
                return f"it checks {branch}'s newest commit"
        branch = protectedBranchOf(pipeline)
        if branch:
            newer = [
                other
                for other in self.all
                if protectedBranchOf(other) == branch and other["number"] > pipeline["number"]
            ]
            if not newer:
                return f"it is the newest {branch} pipeline"
            if not self.arguments.force_protected:
                return f"it is a {branch} pipeline (add --force-protected; a newer {branch} pipeline exists)"
        return None

    def cancelNumbers(self, numbers):
        failures = 0
        for number in numbers:
            pipeline = self.byNumber.get(number)
            if pipeline is None:
                print(f"#{number}: not found among the latest pipelines, skipped")
                failures += 1
                continue
            reason = self.refusal(pipeline)
            if reason:
                print(f"#{number}: not cancelled, {reason}")
                failures += 1
                continue
            if self.arguments.dry_run:
                print(f"would cancel {self.describe(pipeline)}")
                continue
            ok, detail = self.client.cancel(number)
            print(f"{'cancelled' if ok else 'FAILED to cancel'} #{number}" + ("" if ok else f": {detail}"))
            failures += 0 if ok else 1
        return failures

    def superseded(self, key):
        line = [pipeline for pipeline in self.all if woodpeckerKey(pipeline) == key]
        if not line:
            print(f"No pipelines on {key}.")
            return 0
        newest = max(line, key=lambda pipeline: pipeline["number"])
        print(f"Newest on {key}: #{newest['number']} {newest['commit'][:9]} ({newest['status']}), kept")
        older = [
            pipeline["number"]
            for pipeline in line
            if pipeline["status"] in WOODPECKER_ACTIVE
            and pipeline["number"] < newest["number"]
            and pipeline["commit"] != newest["commit"]
        ]
        if not older:
            print("Nothing superseded to cancel.")
            return 0
        return self.cancelNumbers(sorted(older))


class GitHubMode:
    def __init__(self, arguments):
        self.arguments = arguments
        self.heads = {}
        for branch in PROTECTED_BRANCHES:
            head = branchHeadSha(branch)
            if head is None:
                fail(f"could not read {branch}'s head from GitHub (gh api)")
            self.heads[branch] = head

    fields = "databaseId,headBranch,headSha,event,workflowName,createdAt,status,displayTitle"

    def runs(self, extra):
        result = subprocess.run(
            ["gh", "run", "list", "-R", REPOSITORY, "-L", "200", "--json", self.fields] + extra,
            capture_output=True,
            text=True,
        )
        if result.returncode != 0:
            fail(f"gh run list: {result.stderr.strip()}")
        return json.loads(result.stdout)

    def active(self, branch=None):
        found = {}
        for status in GITHUB_ACTIVE:
            for run in self.runs(["--status", status] + (["--branch", branch] if branch else [])):
                found[run["databaseId"]] = run
        return list(found.values())

    @staticmethod
    def created(run):
        return datetime.fromisoformat(run["createdAt"].replace("Z", "+00:00")).timestamp()

    def describe(self, run):
        newest = headMark(self.heads, run["headSha"])
        return (
            f"{run['databaseId']:<12} {run['status']:<11} {run['event']:<12} {run['headBranch']:<20} "
            f"{run['headSha'][:9]}  {formatAge(time.time() - self.created(run)):<8} "
            f"{run['workflowName']}: {firstLine(run.get('displayTitle'), 50)}{newest}"
        )

    def list(self):
        active = self.active()
        if not active:
            print("No queued or in-progress GitHub Actions runs.")
        for run in sorted(active, key=self.created):
            print(self.describe(run))

    def refusal(self, run, history):
        if run["status"] not in GITHUB_ACTIVE:
            return f"it is {run['status']}"
        for branch, head in self.heads.items():
            if run["headSha"] == head:
                return f"it checks {branch}'s newest commit"
        branch = run["headBranch"]
        if branch in PROTECTED_BRANCHES and run["event"] != "pull_request":
            newer = [
                other
                for other in history
                if other["workflowName"] == run["workflowName"]
                and other["headBranch"] == branch
                and self.created(other) > self.created(run)
            ]
            if not newer:
                return f"it is the newest {branch} run of {run['workflowName']}"
            if not self.arguments.force_protected:
                return f"it is a {branch} run (add --force-protected; a newer {branch} run of the workflow exists)"
        return None

    def cancelRuns(self, runs, history):
        failures = 0
        for run in runs:
            reason = self.refusal(run, history)
            if reason:
                print(f"{run['databaseId']}: not cancelled, {reason}")
                failures += 1
                continue
            if self.arguments.dry_run:
                print(f"would cancel {self.describe(run)}")
                continue
            result = subprocess.run(
                ["gh", "run", "cancel", str(run["databaseId"]), "-R", REPOSITORY],
                capture_output=True,
                text=True,
            )
            ok = result.returncode == 0
            print(f"{'cancelled' if ok else 'FAILED to cancel'} {run['databaseId']}" + ("" if ok else f": {result.stderr.strip()}"))
            failures += 0 if ok else 1
        return failures

    def cancelIds(self, ids):
        runs = []
        for runId in ids:
            result = subprocess.run(
                ["gh", "run", "view", str(runId), "-R", REPOSITORY, "--json", self.fields],
                capture_output=True,
                text=True,
            )
            if result.returncode != 0:
                print(f"{runId}: not found, skipped")
                continue
            runs.append(json.loads(result.stdout))
        branches = {run["headBranch"] for run in runs}
        history = [run for branch in branches for run in self.runs(["--branch", branch])]
        return self.cancelRuns(runs, history)

    def superseded(self, branch):
        history = [run for run in self.runs(["--branch", branch]) if run["event"] != "pull_request"]
        if not history:
            print(f"No runs on {branch}.")
            return 0
        targets = []
        for workflow in sorted({run["workflowName"] for run in history}):
            runs = [run for run in history if run["workflowName"] == workflow]
            newest = max(runs, key=self.created)
            print(f"Newest {workflow} on {branch}: {newest['databaseId']} {newest['headSha'][:9]} ({newest['status']}), kept")
            targets += [
                run
                for run in runs
                if run["status"] in GITHUB_ACTIVE
                and self.created(run) < self.created(newest)
                and run["headSha"] != newest["headSha"]
            ]
        if not targets:
            print("Nothing superseded to cancel.")
            return 0
        return self.cancelRuns(sorted(targets, key=self.created), history)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--github", action="store_true", help="GitHub Actions runs instead of Woodpecker pipelines")
    action = parser.add_mutually_exclusive_group()
    action.add_argument("--cancel", nargs="+", type=int, metavar="NUMBER", help="pipeline numbers (GitHub: run ids)")
    action.add_argument("--superseded-on", metavar="BRANCH", help="cancel all running/pending on BRANCH (or pull/N) but the newest")
    parser.add_argument(
        "--force-protected",
        "--force-master",
        dest="force_protected",
        action="store_true",
        help="allow cancelling a superseded pipeline of master or dev",
    )
    parser.add_argument("--dry-run", action="store_true", help="show what would be cancelled")
    parser.add_argument("--ssh-host", default=None, help=f"Woodpecker server over ssh (default {WOODPECKER_SSH_HOST})")
    arguments = parser.parse_args()
    if arguments.ssh_host is None:
        arguments.ssh_host = os.environ.get("END_WOODPECKER_SSH", WOODPECKER_SSH_HOST)

    mode = GitHubMode(arguments) if arguments.github else WoodpeckerMode(arguments)
    if arguments.cancel:
        failures = mode.cancelIds(arguments.cancel) if arguments.github else mode.cancelNumbers(arguments.cancel)
    elif arguments.superseded_on:
        failures = mode.superseded(arguments.superseded_on)
    else:
        mode.list()
        failures = 0
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
