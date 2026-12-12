#!/usr/bin/env python3
"""Signs a test account in to a DEVELOPMENT END server and keeps its refresh token as the game does.

The bot host test (run-bot-host-test-macos.sh) needs a stored sign-in without a person: a development server
(the END server's deploy/end-server.development.json) has a test provider, "development", whose login page takes
just a name. This runs the browser sign-in the game runs (PKCE, /login, /login/development, /auth/token) and writes
the refresh token into the game's file, <user data>/EndOnlineSignIn.json, in end_online::SignInStore's format
({"servers": {"<origin>": {"refresh_token": "..."}}}). A production server refuses the development login.

  dev_sign_in.py store <ws://host:port/relay> <name> <EndOnlineSignIn.json>   sign in, write the file
  dev_sign_in.py refresh <ws://host:port/relay> <EndOnlineSignIn.json>        exit 0 when the stored token still works
                                                                              (and store the rotated one)
Standard library only.
"""
import base64
import hashlib
import json
import os
import re
import sys
import urllib.error
import urllib.parse
import urllib.request


def origin_of(relay_url):
    parsed = urllib.parse.urlparse(relay_url)
    if parsed.scheme not in ("ws", "wss"):
        raise ValueError("not a ws:// or wss:// address: " + relay_url)
    if parsed.scheme == "wss" or parsed.hostname not in ("127.0.0.1", "localhost"):
        raise ValueError("only a local development server: " + relay_url)
    return f"http://{parsed.netloc}"


def post_json(url, body):
    request = urllib.request.Request(url, data=json.dumps(body).encode(), method="POST",
                                     headers={"Content-Type": "application/json"})
    try:
        with urllib.request.urlopen(request, timeout=10) as response:
            return response.status, json.loads(response.read() or b"{}")
    except urllib.error.HTTPError as error:
        return error.code, json.loads(error.read() or b"{}")


def write_store(path, origin, refresh_token):
    store = {"servers": {origin: {"refresh_token": refresh_token}}}
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    descriptor = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
    with os.fdopen(descriptor, "w") as file:
        json.dump(store, file, indent=2)


def store(relay_url, name, path):
    origin = origin_of(relay_url)
    verifier = base64.urlsafe_b64encode(os.urandom(32)).rstrip(b"=").decode()
    challenge = base64.urlsafe_b64encode(hashlib.sha256(verifier.encode()).digest()).rstrip(b"=").decode()
    state = base64.urlsafe_b64encode(os.urandom(16)).rstrip(b"=").decode()
    redirect = "http://127.0.0.1:53682/callback"
    query = urllib.parse.urlencode({"state": state, "code_challenge": challenge, "code_challenge_method": "S256",
                                    "redirect_uri": redirect})
    with urllib.request.urlopen(f"{origin}/login?{query}", timeout=10) as response:
        page = response.read().decode()
    login_id = re.search(r'const loginId = "([A-Za-z0-9_-]+)"', page).group(1)
    status, answer = post_json(f"{origin}/login/development", {"login": login_id, "fields": {"name": name}})
    if status != 200:
        raise RuntimeError(f"the development login failed: {status} {answer}")
    code = urllib.parse.parse_qs(urllib.parse.urlparse(answer["redirect"]).query)["code"][0]
    status, tokens = post_json(f"{origin}/auth/token", {"code": code, "code_verifier": verifier, "redirect_uri": redirect})
    if status != 200:
        raise RuntimeError(f"the code exchange failed: {status} {tokens}")
    write_store(path, origin, tokens["refresh_token"])
    print(f"signed in as \"{tokens['account']['display_name']}\", stored in {path}")


def refresh(relay_url, path):
    origin = origin_of(relay_url)
    with open(path) as file:
        token = json.load(file)["servers"][origin]["refresh_token"]
    status, tokens = post_json(f"{origin}/auth/refresh", {"refresh_token": token})
    if status != 200:
        print(f"the stored refresh token was refused: {status} {tokens}")
        return 1
    write_store(path, origin, tokens["refresh_token"])
    print(f"the stored refresh token works (account \"{tokens['account']['display_name']}\")")
    return 0


def main():
    if len(sys.argv) == 5 and sys.argv[1] == "store":
        store(sys.argv[2], sys.argv[3], sys.argv[4])
        return 0
    if len(sys.argv) == 4 and sys.argv[1] == "refresh":
        return refresh(sys.argv[2], sys.argv[3])
    print(__doc__, file=sys.stderr)
    return 100


if __name__ == "__main__":
    sys.exit(main())
