#!/bin/bash
# Keeps /Applications/END.app (the game, Zero Hour) and /Applications/END Editor.app at the latest
# fork dev: dev holds every merged pull request (master only gets releases), so this is the build
# to play and test on. END_APPS_BRANCH chooses another branch.
#
# The LaunchAgent studio.fnc.end-apps-update runs it every 10 minutes. Each run:
#   - fetches dev into its own clone ($WORK/src; never the developer's checkout) and returns at
#     once when that commit was already handled;
#   - rebuilds only what changed since the installed bundle's commit (the game for engine and build
#     changes, the editor for Editor/ and the libraries it shares), incrementally, at low CPU and I/O
#     priority with a few parallel jobs;
#   - assembles the new bundle next to the old one and swaps them with rename; while the app runs,
#     the new bundle stays staged and is swapped in by a later run once the app has quit;
#   - keeps the installed app when a build fails, logs the error and retries only on a newer commit of the branch.
# It shows no GUI, sends no notifications, opens and kills nothing.
#
# Usage:
#   update-end-apps-macos.sh                    one update (what the LaunchAgent runs)
#   update-end-apps-macos.sh --install-agent    clone if needed, write and load the LaunchAgent
#   update-end-apps-macos.sh --uninstall-agent  unload and remove the LaunchAgent (apps stay)
#   update-end-apps-macos.sh --status           installed and staged commits, last checked commit
#
# Stop:   launchctl bootout gui/$(id -u)/studio.fnc.end-apps-update
# Force:  launchctl kickstart -k gui/$(id -u)/studio.fnc.end-apps-update   (or --force: rebuild
#         and reinstall the branch's current commit even when it was already handled)
# Log:    ~/GeneralsX/var/end-apps-update.log (one build log per app and commit in $WORK/logs)
#
# Settings (environment, or ~/GeneralsX/var/end-apps-update.env, sourced when present):
#   VCPKG_ROOT, VULKAN_SDK   what scripts/build/macos/build-macos-zh.sh needs (it also looks for
#                            them itself in ~/vcpkg, Homebrew and ~/VulkanSDK)
#   END_APPS_BRANCH          the branch to follow (default dev)
#   END_APPS_JOBS            parallel build jobs (default 4)
#   END_APPS_INSTALL_DIR     where the apps go (default /Applications)
#   END_APPS_WORK            clone, build dirs, staged bundles (default
#                            ~/GeneralsX/var/end-apps-build.noindex; .noindex keeps Spotlight and
#                            Launchpad from listing the staged copies)
#   END_APPS_STATE, END_APPS_STAGED, END_APPS_LOG   state dir, staged bundles, log file
# Test switches (see scripts/README.md):
#   END_APPS_FAKE_RUNNING="game editor"   treat these apps as running
#   END_APPS_FAKE_BUILD_FAILURE="game editor"   make these builds fail
#   END_APPS_BASE_COMMIT=<commit>          pretend the installed bundles were built from it

set -uo pipefail

LABEL="studio.fnc.end-apps-update"
VAR_DIR="${HOME}/GeneralsX/var"
ENV_FILE="${VAR_DIR}/end-apps-update.env"
if [[ -f "${ENV_FILE}" ]]; then
    # shellcheck disable=SC1090
    source "${ENV_FILE}"
fi

export PATH="/opt/homebrew/bin:/opt/homebrew/sbin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin:${PATH:-}"

REMOTE_URL="${END_APPS_REMOTE_URL:-https://github.com/fnc12/END.git}"
BRANCH="${END_APPS_BRANCH:-dev}"
WORK="${END_APPS_WORK:-${VAR_DIR}/end-apps-build.noindex}"
SRC="${WORK}/src"
STATE="${END_APPS_STATE:-${WORK}/state}"
STAGED="${END_APPS_STAGED:-${WORK}/staged}"
BUILD_LOGS="${WORK}/logs"
LOG="${END_APPS_LOG:-${VAR_DIR}/end-apps-update.log}"
LOG_LIMIT_BYTES=$((2 * 1024 * 1024))
INSTALL_DIR="${END_APPS_INSTALL_DIR:-/Applications}"
JOBS="${END_APPS_JOBS:-4}"
LOCK="${STATE}/update.lock"
LSREGISTER="/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister"

# Low priority for everything heavy: nice 15, the utility QoS clamp (it still may use the
# performance cores, unlike "background", which would leave the build two efficiency cores) and
# throttled disk I/O.
LOW_PRIORITY=(nice -n 15 taskpolicy -c utility -d throttle)

app_bundle_name() {
    case "$1" in
        game) echo "END.app" ;;
        editor) echo "END Editor.app" ;;
    esac
}

app_display_name() {
    case "$1" in
        game) echo "END" ;;
        editor) echo "END Editor" ;;
    esac
}

app_bundle_id() {
    case "$1" in
        game) echo "studio.fnc.end" ;;
        editor) echo "studio.fnc.end-editor" ;;
    esac
}

log() {
    mkdir -p "$(dirname "${LOG}")"
    printf '%s [%s] %s\n' "$(date '+%Y-%m-%d %H:%M:%S')" "$$" "$*" >> "${LOG}"
}

rotate_log() {
    if [[ -f "${LOG}" ]] && (( $(stat -f %z "${LOG}") > LOG_LIMIT_BYTES )); then
        mv -f "${LOG}" "${LOG}.1"
    fi
    # Build logs of old commits: keep the newest 20.
    if [[ -d "${BUILD_LOGS}" ]]; then
        ls -1t "${BUILD_LOGS}"/*.log 2>/dev/null | tail -n +21 | while IFS= read -r old; do rm -f "${old}"; done
    fi
}

acquire_lock() {
    mkdir -p "${STATE}"
    if mkdir "${LOCK}" 2>/dev/null; then
        echo "$$" > "${LOCK}/pid"
        return 0
    fi
    local holder
    holder="$(cat "${LOCK}/pid" 2>/dev/null || true)"
    if [[ -n "${holder}" ]] && kill -0 "${holder}" 2>/dev/null; then
        return 1
    fi
    # The holder is gone (killed, Mac restarted): take the lock over.
    rm -rf "${LOCK}"
    mkdir "${LOCK}" 2>/dev/null || return 1
    echo "$$" > "${LOCK}/pid"
    log "took over a stale lock of ${holder:-unknown}"
    return 0
}

release_lock() {
    if [[ "$(cat "${LOCK}/pid" 2>/dev/null)" == "$$" ]]; then
        rm -rf "${LOCK}"
    fi
}

# The commit a bundle was built from (its ENDCommit key), "" when there is none.
bundle_commit() {
    local plist="$1/Contents/Info.plist"
    [[ -f "${plist}" ]] || return 0
    /usr/libexec/PlistBuddy -c "Print :ENDCommit" "${plist}" 2>/dev/null || true
}

regex_escape() {
    sed 's/[][\.*^$(){}?+|/]/\\&/g' <<<"$1"
}

app_running() {
    local app="$1"
    if [[ " ${END_APPS_FAKE_RUNNING:-} " == *" ${app} "* ]]; then
        return 0
    fi
    pgrep -qf -- "$(regex_escape "${INSTALL_DIR}/$(app_bundle_name "${app}")/Contents/")"
}

# Whether the changes between two commits concern an app. An unknown base commit (history
# rewritten, bundle from elsewhere) always does.
# (Not grep -q -v: BSD grep -qv succeeds on empty input.)
needs_rebuild() {
    local app="$1" base="$2" target="$3" changed relevant=""
    if ! changed="$(git -C "${SRC}" diff --name-only "${base}" "${target}" 2>/dev/null)"; then
        return 0
    fi
    changed="$(grep -vE '(\.md$|^$)' <<<"${changed}" || true)"
    case "${app}" in
        editor)
            relevant="$(grep -E '^(Editor/|cmake/|Core/Libraries/Source/(EndTriggers|EndMap)/)' <<<"${changed}" || true)"
            ;;
        game)
            # Editor/core/ too: it makes the app's EndMaps.big (build_app).
            relevant="$(grep -vE '^(Editor/|docs/|\.github/|Tests/|references/|GeneralsReplays|Generals/|ios/|web/|flatpak/)' <<<"${changed}" || true)"
            relevant+="$(grep -E '^Editor/core/' <<<"${changed}" || true)"
            ;;
    esac
    [[ -n "${relevant}" ]]
}

# Builds one app at the checked out commit into "$2" (a .app path). Output goes to "$3".
# Every step checks its own result: build_app runs as an `if` condition, where bash ignores set -e,
# also in subshells.
build_app() {
    local app="$1" out="$2" build_log="$3"
    if [[ " ${END_APPS_FAKE_BUILD_FAILURE:-} " == *" ${app} "* ]]; then
        echo "END_APPS_FAKE_BUILD_FAILURE: the ${app} build fails on purpose" >> "${build_log}"
        return 1
    fi
    (
        cd "${SRC}" || exit 1
        export GX_BUILD_JOBS="${JOBS}"
        export CMAKE_BUILD_PARALLEL_LEVEL="${JOBS}"
        case "${app}" in
            game)
                local configure_args=()
                if [[ -f build/macos-vulkan/CMakeCache.txt ]]; then
                    # cmake --build re-runs the configure step by itself when a CMake file changed.
                    configure_args=(--build-only)
                fi
                # (bash 3.2 calls an empty "${array[@]}" unbound under set -u.)
                "${LOW_PRIORITY[@]}" ./scripts/build/macos/build-macos-zh.sh ${configure_args[@]+"${configure_args[@]}"} || exit 1
                GX_BUNDLE_APP_OUTPUT="${out}" "${LOW_PRIORITY[@]}" ./scripts/build/macos/bundle-macos-zh.sh || exit 1
                # GeneralsX @build fnc12 15/12/2026 END's official maps ("Straight to Hormuz") made from this commit,
                # where the release puts them (Contents/Resources/EndMaps.big): before, the app had none and its END
                # Maps tab was empty. Needs the Mac's game data (~/GeneralsX, as the map tests).
                "${LOW_PRIORITY[@]}" cmake -S Editor/core -B build/editor-cli -DCMAKE_BUILD_TYPE=Release -DEND_EDITOR_BUILD_TESTS=OFF || exit 1
                "${LOW_PRIORITY[@]}" cmake --build build/editor-cli --target end-editor-cli || exit 1
                "${LOW_PRIORITY[@]}" ./scripts/release/build-end-maps.sh build/editor-cli/end-editor-cli "${out}/Contents/Resources/EndMaps.big" || exit 1
                ;;
            editor)
                "${LOW_PRIORITY[@]}" ./Editor/macos/build.sh || exit 1
                rm -rf "${out}"
                ditto "build/editor-macos/END Editor.app" "${out}" || exit 1
                ;;
        esac
    ) >> "${build_log}" 2>&1
}

# Names, bundle id and version of a staged bundle, then an ad-hoc signature over all of it.
stamp_bundle() {
    local app="$1" bundle="$2" commit="$3"
    local plist="${bundle}/Contents/Info.plist" short date
    short="$(git -C "${SRC}" rev-parse --short=9 "${commit}")"
    date="$(TZ=UTC git -C "${SRC}" log -1 --date=format-local:%Y.%m.%d --format=%cd "${commit}")"
    plutil -replace CFBundleName -string "$(app_display_name "${app}")" "${plist}" || return 1
    plutil -replace CFBundleDisplayName -string "$(app_display_name "${app}")" "${plist}" || return 1
    plutil -replace CFBundleIdentifier -string "$(app_bundle_id "${app}")" "${plist}" || return 1
    plutil -replace CFBundleShortVersionString -string "${date}-${short}" "${plist}" || return 1
    plutil -replace CFBundleVersion -string "${date}.${short}" "${plist}" || return 1
    plutil -replace CFBundleGetInfoString -string "${BRANCH} ${short} (${date})" "${plist}" || return 1
    plutil -replace ENDCommit -string "${commit}" "${plist}" || return 1
    plutil -replace ENDBuildDate -string "$(date -u '+%Y-%m-%dT%H:%M:%SZ')" "${plist}" || return 1
    codesign --force --sign - "${bundle}" >/dev/null 2>&1 || return 1
    codesign --verify --deep --strict "${bundle}" >/dev/null 2>&1 || return 1
}

# Moves the staged bundle of an app into place unless the app runs. Returns 0 when nothing is
# staged any more.
install_staged() {
    local app="$1" name new dest old commit
    name="$(app_bundle_name "${app}")"
    new="${STAGED}/${name}"
    dest="${INSTALL_DIR}/${name}"
    old="${STAGED}/${name%.app}.old.app"
    [[ -d "${new}" ]] || return 0
    commit="$(bundle_commit "${new}")"
    if app_running "${app}"; then
        if [[ ! -f "${STAGED}/${app}.waiting" || "$(cat "${STAGED}/${app}.waiting")" != "${commit}" ]]; then
            log "${name} is running: ${commit:0:9} stays staged in ${STAGED} until it quits"
            echo "${commit}" > "${STAGED}/${app}.waiting"
        fi
        return 1
    fi
    rm -rf "${old}"
    mkdir -p "${INSTALL_DIR}"
    if [[ -e "${dest}" ]] && ! mv "${dest}" "${old}"; then
        log "error: cannot move the old ${dest} aside"
        return 1
    fi
    if ! mv "${new}" "${dest}"; then
        log "error: cannot move ${new} to ${dest}; restoring the old one"
        [[ -e "${old}" ]] && mv "${old}" "${dest}"
        return 1
    fi
    rm -rf "${old}" "${STAGED}/${app}.waiting"
    if [[ -x "${LSREGISTER}" ]]; then
        "${LSREGISTER}" -f "${dest}" >/dev/null 2>&1 || true
    fi
    log "installed ${dest} at ${commit:0:9}"
    return 0
}

update_app() {
    local app="$1" target="$2" name dest installed staged base build_log
    name="$(app_bundle_name "${app}")"
    dest="${INSTALL_DIR}/${name}"
    installed="$(bundle_commit "${dest}")"
    staged="$(bundle_commit "${STAGED}/${name}")"
    if [[ "${staged}" == "${target}" ]]; then
        return 0
    fi
    if [[ -n "${END_APPS_BASE_COMMIT:-}" ]]; then
        installed="${END_APPS_BASE_COMMIT}"
    fi
    if [[ "${installed}" == "${target}" && "${FORCE}" -eq 0 ]]; then
        return 0
    fi
    base="${staged:-${installed}}"
    if [[ -n "${base}" && "${FORCE}" -eq 0 ]] && ! needs_rebuild "${app}" "${base}" "${target}"; then
        log "${name}: nothing of it changed since ${base:0:9}, kept"
        return 0
    fi
    mkdir -p "${BUILD_LOGS}" "${STAGED}"
    build_log="${BUILD_LOGS}/${app}-${target:0:9}.log"
    : > "${build_log}"
    log "${name}: building ${target:0:9} (log ${build_log})"
    local started=${SECONDS}
    local building="${STAGED}/${name%.app}.building.app"
    if ! build_app "${app}" "${building}" "${build_log}"; then
        rm -rf "${building}"
        log "error: ${name} build of ${target:0:9} failed after $((SECONDS - started)) s; ${dest} stays at ${installed:0:9}. Last lines:"
        tail -n 15 "${build_log}" | sed 's/^/    /' >> "${LOG}"
        return 1
    fi
    if ! stamp_bundle "${app}" "${building}" "${target}"; then
        rm -rf "${building}"
        log "error: ${name} at ${target:0:9}: stamping or signing the bundle failed; ${dest} stays"
        return 1
    fi
    rm -rf "${STAGED:?}/${name}"
    mv "${building}" "${STAGED}/${name}"
    log "${name}: built ${target:0:9} in $((SECONDS - started)) s"
    install_staged "${app}" || true
    return 0
}

ensure_clone() {
    if [[ -d "${SRC}/.git" ]]; then
        return 0
    fi
    mkdir -p "${WORK}"
    log "cloning ${REMOTE_URL} into ${SRC}"
    git clone --quiet --single-branch --branch "${BRANCH}" --origin fork "${REMOTE_URL}" "${SRC}" >> "${LOG}" 2>&1
}

run_update() {
    rotate_log
    if ! acquire_lock; then
        echo "another update runs (pid $(cat "${LOCK}/pid" 2>/dev/null)); nothing done" >&2
        return 0
    fi
    trap release_lock EXIT

    # Bundles staged while their app ran go in first.
    install_staged game || true
    install_staged editor || true

    if ! ensure_clone; then
        log "error: cannot clone ${REMOTE_URL}"
        return 1
    fi
    # An explicit refspec: the clone may be single-branch on another branch (it followed master before 16/12/2026).
    if ! git -C "${SRC}" fetch --quiet fork "+refs/heads/${BRANCH}:refs/remotes/fork/${BRANCH}" 2>> "${LOG}"; then
        log "error: git fetch failed (offline?), next try in 10 minutes"
        return 1
    fi
    local target
    target="$(git -C "${SRC}" rev-parse "fork/${BRANCH}")"
    if [[ "$(cat "${STATE}/checked" 2>/dev/null)" == "${target}" && "${FORCE}" -eq 0 && -z "${END_APPS_BASE_COMMIT:-}" ]]; then
        return 0
    fi
    log "${BRANCH} is ${target:0:9}"
    if ! git -C "${SRC}" checkout --quiet --force --detach "${target}" 2>> "${LOG}"; then
        log "error: cannot check out ${target:0:9}"
        return 1
    fi
    local failed=0
    update_app game "${target}" || failed=1
    update_app editor "${target}" || failed=1
    # Also a failed build: a broken commit is not rebuilt every 10 minutes, only a newer commit is.
    echo "${target}" > "${STATE}/checked"
    if (( failed )); then
        log "done with errors at ${target:0:9}"
        return 1
    fi
    log "done at ${target:0:9}"
}

print_status() {
    local app name
    for app in game editor; do
        name="$(app_bundle_name "${app}")"
        echo "${INSTALL_DIR}/${name}: $(bundle_commit "${INSTALL_DIR}/${name}" | cut -c1-9)" \
             "staged: $(bundle_commit "${STAGED}/${name}" | cut -c1-9)"
    done
    echo "last checked ${BRANCH}: $(cut -c1-9 "${STATE}/checked" 2>/dev/null)"
    local agent
    if agent="$(launchctl print "gui/$(id -u)/${LABEL}" 2>/dev/null)"; then
        grep -m 1 -E $'^\tstate = ' <<<"${agent}"
        grep -m 1 -E $'^\tlast exit code = ' <<<"${agent}"
    else
        echo "LaunchAgent ${LABEL} not loaded"
    fi
}

install_agent() {
    ensure_clone || { echo "cannot clone ${REMOTE_URL}" >&2; return 1; }
    local plist="${HOME}/Library/LaunchAgents/${LABEL}.plist"
    mkdir -p "${HOME}/Library/LaunchAgents" "${VAR_DIR}"
    # The agent runs the script of the build clone, so it updates itself with the branch.
    cat > "${plist}" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>Label</key><string>${LABEL}</string>
    <key>ProgramArguments</key>
    <array>
        <string>/bin/bash</string>
        <string>${SRC}/scripts/tooling/update-end-apps-macos.sh</string>
    </array>
    <key>StartInterval</key><integer>600</integer>
    <key>RunAtLoad</key><true/>
    <key>Nice</key><integer>15</integer>
    <key>LowPriorityIO</key><true/>
    <key>StandardOutPath</key><string>${VAR_DIR}/end-apps-update.agent.log</string>
    <key>StandardErrorPath</key><string>${VAR_DIR}/end-apps-update.agent.log</string>
</dict>
</plist>
PLIST
    plutil -lint "${plist}" >/dev/null
    launchctl bootout "gui/$(id -u)/${LABEL}" 2>/dev/null || true
    launchctl bootstrap "gui/$(id -u)" "${plist}"
    echo "loaded ${plist}"
}

uninstall_agent() {
    local plist="${HOME}/Library/LaunchAgents/${LABEL}.plist"
    launchctl bootout "gui/$(id -u)/${LABEL}" 2>/dev/null || true
    rm -f "${plist}"
    echo "removed ${plist}; the installed apps stay"
}

main() {
    FORCE=0
    case "${1:-}" in
        --install-agent) install_agent ;;
        --uninstall-agent) uninstall_agent ;;
        --status) print_status ;;
        --force) FORCE=1; run_update ;;
        "") run_update ;;
        *) echo "usage: $0 [--force|--status|--install-agent|--uninstall-agent]" >&2; return 2 ;;
    esac
}

# The whole script is parsed before main runs: the checkout below rewrites this very file.
main "$@"; exit $?
