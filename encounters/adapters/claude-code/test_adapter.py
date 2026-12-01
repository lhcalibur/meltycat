import fcntl
import json
import os
import re
import subprocess
import sys
import tempfile
import time
import unittest
from datetime import datetime, timezone

ADAPTER = os.path.join(os.path.dirname(os.path.abspath(__file__)), "adapter.py")


class AdapterTests(unittest.TestCase):
    def setUp(self):
        self.home = tempfile.TemporaryDirectory()
        self.signals = os.path.join(self.home.name, "Library", "Application Support", "meltycat", "signals")
        self.locks = os.path.join(os.path.dirname(self.signals), "signal-locks")

    def tearDown(self):
        self.home.cleanup()

    def run_hook(self, name, session="s1", prompt="p1", raw=None):
        event = {"hook_event_name": name}
        if session is not None:
            event["session_id"] = session
        if prompt is not None:
            event["prompt_id"] = prompt
        started = time.monotonic()
        result = subprocess.run([sys.executable, "-I", ADAPTER], input=raw if raw is not None else json.dumps(event),
                                capture_output=True, text=True, env={"HOME": self.home.name}, timeout=5)
        self.assertEqual((result.returncode, result.stdout, result.stderr), (0, "", ""))
        return time.monotonic() - started

    def path(self, instance="s1"):
        return os.path.join(self.signals, f"claude-code.{instance}.json")

    def snapshot(self, instance="s1"):
        with open(self.path(instance)) as f:
            return json.load(f)

    def age(self, seconds, instance="s1"):
        then = time.time() - seconds
        os.utime(self.path(instance), (then, then))

    def test_prompt_starts_a_working_snapshot(self):
        self.run_hook("UserPromptSubmit")
        snap = self.snapshot()
        self.assertEqual({k: snap[k] for k in ("protocol", "protocolVersion", "source", "instance", "state", "turn",
                                               "ttlSeconds")},
                         {"protocol": "meltycat-signal", "protocolVersion": 1, "source": "claude-code",
                          "instance": "s1", "state": "working", "turn": "p1", "ttlSeconds": 300})
        written = datetime.strptime(snap["updatedAt"], "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=timezone.utc)
        self.assertLess(abs((datetime.now(timezone.utc) - written).total_seconds()), 5)
        self.assertEqual(os.listdir(self.signals), ["claude-code.s1.json"])

    def test_a_new_prompt_replaces_another_turn(self):
        self.run_hook("UserPromptSubmit", prompt="p1")
        self.run_hook("UserPromptSubmit", prompt="p2")
        self.assertEqual(self.snapshot()["turn"], "p2")

    def test_tool_use_refreshes_only_its_own_turn_and_at_most_every_five_seconds(self):
        self.run_hook("PreToolUse")
        self.assertFalse(os.path.exists(self.path()))
        self.run_hook("UserPromptSubmit")
        self.age(3)
        self.run_hook("PreToolUse")
        self.assertGreater(time.time() - os.path.getmtime(self.path()), 2)
        self.age(6)
        self.run_hook("PreToolUse", prompt="other")
        self.assertGreater(time.time() - os.path.getmtime(self.path()), 5)
        self.run_hook("PreToolUse")
        self.assertLess(time.time() - os.path.getmtime(self.path()), 2)

    def test_only_the_four_hooked_events_act(self):
        self.run_hook("UserPromptSubmit")
        self.age(6)
        for name in ("PostToolUse", "PermissionRequest", "Notification", "SubagentStop"):
            self.run_hook(name)
        self.assertEqual(self.snapshot()["state"], "working")
        self.assertGreater(time.time() - os.path.getmtime(self.path()), 5)

    def test_hooks_are_the_four_events_and_only_tool_use_is_async(self):
        hooks = json.load(open(os.path.join(os.path.dirname(ADAPTER), "hooks.json")))["hooks"]
        self.assertEqual(sorted(hooks), ["PreToolUse", "SessionEnd", "Stop", "UserPromptSubmit"])
        asynchronous = {name for name, entries in hooks.items()
                        for entry in entries for hook in entry["hooks"] if hook.get("async")}
        self.assertEqual(asynchronous, {"PreToolUse"})

    def test_stop_removes_only_its_own_turn(self):
        self.run_hook("UserPromptSubmit", prompt="p2")
        self.run_hook("Stop", prompt="p1")
        self.assertTrue(os.path.exists(self.path()))
        self.run_hook("Stop", prompt="p2")
        self.assertFalse(os.path.exists(self.path()))
        self.run_hook("UserPromptSubmit")
        self.run_hook("SessionEnd")
        self.assertFalse(os.path.exists(self.path()))

    def test_events_without_a_turn_never_remove_a_turn(self):
        self.run_hook("UserPromptSubmit")
        self.run_hook("SessionEnd", prompt=None)
        self.assertTrue(os.path.exists(self.path()))
        self.run_hook("UserPromptSubmit", session="s2", prompt=None)
        self.assertNotIn("turn", self.snapshot("s2"))
        self.run_hook("Stop", session="s2", prompt=None)
        self.assertFalse(os.path.exists(self.path("s2")))

    def test_sessions_keep_to_their_own_files(self):
        self.run_hook("UserPromptSubmit", session="s1")
        self.run_hook("UserPromptSubmit", session="s2")
        self.run_hook("Stop", session="s2")
        self.assertEqual(sorted(os.listdir(self.signals)), ["claude-code.s1.json"])

    def test_instance_is_mapped_and_truncated(self):
        self.run_hook("UserPromptSubmit", session="a/b c." + "x" * 80, prompt="t:1")
        names = os.listdir(self.signals)
        self.assertEqual(names, ["claude-code.a-b-c-" + "x" * 58 + ".json"])
        self.assertEqual(self.snapshot(names[0][len("claude-code."):-len(".json")])["turn"], "t-1")

    def test_bad_input_and_unknown_events_do_nothing_quietly(self):
        for raw in ("", "not json", "[1, 2]", json.dumps({"hook_event_name": "Notification", "session_id": "s1"}),
                    json.dumps({"hook_event_name": "UserPromptSubmit"})):
            self.run_hook("UserPromptSubmit", raw=raw)
        self.assertFalse(os.path.exists(self.signals) and os.listdir(self.signals))

    def test_a_held_lock_means_doing_nothing_in_time(self):
        os.makedirs(self.locks)
        with open(os.path.join(self.locks, "claude-code.lock"), "a") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            elapsed = self.run_hook("UserPromptSubmit")
        self.assertFalse(os.path.exists(self.path()))
        self.assertLess(elapsed, 1)

    def test_no_temporary_files_are_left(self):
        self.run_hook("UserPromptSubmit")
        self.age(6)
        self.run_hook("PreToolUse")
        self.run_hook("Stop")
        self.assertEqual(os.listdir(self.signals), [])


class GuideTests(unittest.TestCase):
    def test_the_guide_carries_this_adapter_and_these_hooks(self):
        here = os.path.dirname(ADAPTER)
        guide = open(os.path.join(here, "..", "..", "GUIDE.md")).read()
        blocks = re.findall(r"^```(\w+)\n(.*?)^```$", guide, re.M | re.S)
        self.assertIn(("python", open(ADAPTER).read()), blocks)
        self.assertIn(("json", open(os.path.join(here, "hooks.json")).read()), blocks)


if __name__ == "__main__":
    unittest.main()
