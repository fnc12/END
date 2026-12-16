#!/usr/bin/env python3
# GeneralsX @build fnc12 14/12/2026 Prints the base commit the Woodpecker step "format" (.woodpecker/linux.yaml)
# checks against with scripts/format-changed.sh --check, so it checks exactly the C and C++ files this pipeline
# brought in, never the history before the formatting rule.
#   pull request: the target branch (fetched as refs/remotes/ci/base by the step).
#   manual run on a feature branch (since 16/12/2026 the pull requests' CI is started by hand on their branch): dev,
#                 fetched as refs/remotes/ci/base by the step, so the whole branch is checked, not its last commit.
#   push, manual: the commit of the newest earlier pipeline of the branch whose "format" step passed. Pushes cancel
#                 the pipelines still running (the repository's setting), so the previous pipeline's commit alone
#                 would leave a cancelled push's files unchecked. Without such a pipeline (or without the server's
#                 API): the previous pipeline's commit (CI_PREV_COMMIT_SHA), else the first parent.
# Never older than FORMAT_RULE_COMMIT, the merge that brought the rule in: what came before it is not checked.
import json
import os
import subprocess
import sys
import urllib.request

FORMAT_RULE_COMMIT = "40276e8d1f8f99601041b97b30a8ada0cbba5b56"
WORKFLOW = "linux"
STEP = "format"
PIPELINES_LOOKED_AT = 40
PROTECTED_BRANCHES = ("master", "dev")


def git(*arguments):
    return subprocess.run(["git", *arguments], capture_output=True, text=True)


def is_commit(revision):
    return bool(revision) and git("cat-file", "-e", revision + "^{commit}").returncode == 0


def is_ancestor(older, newer):
    return git("merge-base", "--is-ancestor", older, newer).returncode == 0


def fetch_json(url):
    with urllib.request.urlopen(url, timeout=20) as answer:
        return json.load(answer)


def last_checked_commit():
    server = os.environ.get("CI_SYSTEM_URL", "").rstrip("/")
    repository = os.environ.get("CI_REPO", "")
    branch = os.environ.get("CI_COMMIT_BRANCH", "")
    number = int(os.environ.get("CI_PIPELINE_NUMBER", "0") or 0)
    if not server or not repository or not branch or not number:
        return None
    try:
        repository_id = fetch_json(f"{server}/api/repos/lookup/{repository}")["id"]
        pipelines = fetch_json(f"{server}/api/repos/{repository_id}/pipelines?per_page={PIPELINES_LOOKED_AT}")
        for pipeline in sorted(pipelines, key=lambda pipeline: pipeline["number"], reverse=True):
            if pipeline["number"] >= number or pipeline["branch"] != branch or pipeline["event"] == "pull_request":
                continue
            details = fetch_json(f"{server}/api/repos/{repository_id}/pipelines/{pipeline['number']}")
            for workflow in details.get("workflows") or []:
                if workflow.get("name") != WORKFLOW:
                    continue
                for step in workflow.get("children") or []:
                    if step.get("name") == STEP and step.get("state") == "success":
                        return pipeline["commit"]
    except (OSError, ValueError, KeyError) as error:
        print(f"format base: no answer from the CI server ({error})", file=sys.stderr)
    return None


def main():
    event = os.environ.get("CI_PIPELINE_EVENT", "")
    branch = os.environ.get("CI_COMMIT_BRANCH", "")
    feature_run = event == "manual" and branch not in PROTECTED_BRANCHES
    if (event == "pull_request" or feature_run) and is_commit("refs/remotes/ci/base"):
        print("refs/remotes/ci/base")
        return
    base = None
    for candidate in (last_checked_commit(), os.environ.get("CI_PREV_COMMIT_SHA", "")):
        if not candidate:
            continue
        if not is_commit(candidate):
            git("fetch", "-q", "origin", candidate)
        if is_commit(candidate):
            base = candidate
            break
    if base is None:
        base = "HEAD^"
    if is_commit(FORMAT_RULE_COMMIT) and is_ancestor(base, FORMAT_RULE_COMMIT) and is_ancestor(FORMAT_RULE_COMMIT, "HEAD"):
        base = FORMAT_RULE_COMMIT
    print(base)


if __name__ == "__main__":
    main()
