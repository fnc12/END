"""GeneralsX @build fnc12 11/12/2026 compare-platform-results.sh: the cross-platform comparison of the replay and
campaign CRCs (END's own CI, .woodpecker/compare.yaml) passes only when every platform agrees.

    python3 -I scripts/qa/replays/test_compare_platform_results.py
"""
import os
import subprocess
import tempfile
import unittest

SCRIPT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "compare-platform-results.sh")
NAMEKEYS = "NAMEKEY_TABLE stage=game count=4242 hash=ABCD1234 player0=17\n"


def write(path, text, newline="\n"):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", newline="") as stream:
        stream.write(text.replace("\n", newline))


def platform(root, name, crcs="100 AAAA\n200 BBBB\n", namekeys=NAMEKEYS, campaign="USA 1 MD_USA01 CCCC\n",
             newline="\n"):
    write(os.path.join(root, name, "replay1.crc"), crcs, newline)
    write(os.path.join(root, name, "replay1.namekeys"), namekeys, newline)
    if campaign is not None:
        write(os.path.join(root, name, "campaign", "crc.txt"), campaign, newline)


def compare(root):
    result = subprocess.run(["bash", SCRIPT, root], capture_output=True, text=True)
    return result.returncode, result.stdout


class ComparePlatformResults(unittest.TestCase):
    def test_equal_platforms_pass_whatever_their_line_endings(self):
        with tempfile.TemporaryDirectory() as root:
            platform(root, "linux-x64")
            platform(root, "macos-arm64")
            platform(root, "windows-x86", newline="\r\n")
            code, output = compare(root)
            self.assertEqual(code, 0, output)
            self.assertIn("PASS  replay1 windows-x86", output)
            self.assertIn("PASS  campaign macos-arm64: 1 missions, equal", output)

    def test_a_different_crc_fails(self):
        with tempfile.TemporaryDirectory() as root:
            platform(root, "linux-x64")
            platform(root, "macos-arm64", crcs="100 AAAA\n200 BBBC\n")
            code, output = compare(root)
            self.assertEqual(code, 1, output)
            self.assertIn("FAIL  replay1 macos-arm64: CRCs DIFFERENT", output)

    def test_a_different_name_key_table_fails(self):
        with tempfile.TemporaryDirectory() as root:
            platform(root, "linux-x64")
            platform(root, "macos-arm64", namekeys=NAMEKEYS.replace("hash=ABCD1234", "hash=ABCD1235"))
            code, output = compare(root)
            self.assertEqual(code, 1, output)

    def test_a_different_campaign_mission_fails(self):
        with tempfile.TemporaryDirectory() as root:
            platform(root, "linux-x64")
            platform(root, "macos-arm64", campaign="USA 1 MD_USA01 DDDD\n")
            code, output = compare(root)
            self.assertEqual(code, 1, output)
            self.assertIn("FAIL  campaign macos-arm64: DIFFERENT", output)

    def test_missing_results_fail(self):
        with tempfile.TemporaryDirectory() as root:
            platform(root, "linux-x64")
            code, output = compare(root)
            self.assertEqual(code, 1, output)
            self.assertIn("at least two platforms", output)
            platform(root, "macos-arm64", campaign=None)
            os.remove(os.path.join(root, "macos-arm64", "replay1.crc"))
            code, output = compare(root)
            self.assertEqual(code, 1, output)
            self.assertIn("missing", output)
            self.assertIn("FAIL  campaign macos-arm64: no mission CRCs", output)


if __name__ == "__main__":
    unittest.main()
