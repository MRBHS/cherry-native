#!/usr/bin/env python3
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
from xml.sax.saxutils import escape

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "scripts"))
from bench_android import benchmark_env, flush_cache, registered_game, report

TIMING = """frame	name	value
1	@t_s	5.000
1	@frame_ms	10
2	@t_s	5.050
2	@frame_ms	33.3
3	@t_s	5.080
3	@frame_ms	33.4
2	@gpu_ms	9
4	@t_s	5.147
4	@frame_ms	66.7
5	@t_s	5.271
5	@frame_ms	124
6	@t_s	5.300
6	@frame_ms	150
"""
LOG = """[dm] [vk] driver: test driver
[dm] [vk] pipeline cache /bench/vk_pipelines.bin: 128 bytes read (its stamp lists 2 shaders, 0 stale)
[dm] [vk] prewarm list /bench/vk_pipelines.keys: 3 pipeline keys (2 of earlier runs on this device, 1 more from the profile's seed list)
[dm] [mark] frame 1: 400 draws (DM_MARK_DRAWS 400, 5 frames in a row), 5.00 s from process start, wall clock 12345.000
[dm] [longframe] frame 1 (5.00 s) whole frame 10.0 ms
[dm] [longframe] frame 3 (5.08 s) whole frame 33.4 ms
[dm] [longframe] frame 5 (5.27 s) whole frame 124.0 ms
[dm] [longframe] frame 5 (5.27 s) whole frame 124.0 ms
[dm] [longframe] frame 6 (5.30 s) whole frame 150.0 ms
[dm] [RED] vk: GPU hang: fence 7 not reached
"""


class BenchAndroid(unittest.TestCase):
    def test_imported_game_matches_registered_path_and_title(self):
        title = "0100000000000001"
        game = "/storage/emulated/0/Download/Title & Subtitle [0100000000000001].nup"
        cards = [{"title_id": title, "game": game},
                 {"title_id": title, "game": "/sdcard/Download/Another Build.nup"}]

        def prefs():
            return f'<map><string name="list">{escape(json.dumps(cards))}</string></map>'

        self.assertEqual(registered_game(prefs(), title, game.replace("/storage/emulated/0", "/sdcard")), game)
        with self.assertRaisesRegex(ValueError, "found 2"):
            registered_game(prefs(), title, None)
        with self.assertRaisesRegex(ValueError, "found 0"):
            registered_game(prefs(), title, "/sdcard/Unknown.nup")
        cards.append({"title_id": "0100000000000000", "game": game.replace("/storage/emulated/0", "/sdcard")})
        with self.assertRaisesRegex(ValueError, "another title"):
            registered_game(prefs(), title, game)

    def test_cache_flush_waits_for_new_drain_after_backgrounding(self):
        class FakeAdb:
            def __init__(self):
                self.counts = iter(("1", "1", "2"))
                self.started = None

            def remote(self, command, *, check):
                assert "graphics suspended" in command
                return next(self.counts)

            def shell(self, *args):
                self.started = args

        adb = FakeAdb()
        component = "dev.nxnative.android.test/dev.nxnative.android.MainActivity"
        with patch("bench_android.time.sleep") as sleep:
            result = flush_cache(adb, component, "/bench/test.log", lambda: "123", "123", 12)
        self.assertEqual(adb.started, ("am", "start", "-n", component))
        sleep.assert_called_once()
        self.assertEqual(result, "drained")

    def test_exact_metrics_with_aligned_boundaries(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            tsv, log = root / "frames.tsv", root / "game.log"
            tsv.write_text(TIMING)
            log.write_text(LOG)
            result = report(tsv, log, None, None, 0.05, 0.25, "scene_mark")
            self.assertEqual(result["window"]["end_s"], 5.3)
            self.assertEqual(result["metrics"], {
                "frames": 4, "host_fps": 16.0, "frame_p50_ms": 33.4, "frame_p95_ms": 124.0,
                "frame_p99_ms": 124.0, "worst_frame_ms": 124.0, "frames_over_33_3_ms": 3,
                "frames_over_66_7_ms": 1,
            })
            self.assertEqual(result["run_status"], "failure_logged")
            self.assertEqual(result["cache_reads"][0]["bytes"], 128)
            self.assertEqual(result["prewarm_reads"][0]["device_keys"], 2)

    def test_sampled_and_truncated_runs_have_no_full_metrics(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            tsv, log = root / "frames.tsv", root / "game.log"
            log.write_text(LOG)
            for rows in (None, TIMING.split("6\t@t_s")[0], TIMING.replace("4\t@frame_ms\t66.7\n", ""),
                         TIMING.replace("4\t@t_s\t5.147\n", "")):
                if rows is not None:
                    tsv.write_text(rows)
                result = report(tsv if rows else None, log, None, None, 0, 0.3, "first_timed_frame")
                self.assertIsNone(result["metrics"])
                self.assertEqual(result["longframe_samples"], {
                    "entries": 3, "largest_logged_frame_ms": 124.0,
                    "logged_frames_over_33_3_ms": 2, "logged_frames_over_66_7_ms": 1,
                })

    def test_temporary_environment_restores_original_after_failure(self):
        class LocalShell:
            def remote(self, command, *, data=None):
                subprocess.run(["/bin/sh", "-c", command], input=data, check=True)

        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            env, run = root / "env.txt", root / "run"
            run.mkdir()
            original = b"# comment\r\nDM_KEYS=original"
            env.write_bytes(original)
            with self.assertRaisesRegex(RuntimeError, "simulation"):
                with benchmark_env(LocalShell(), env, run, {"DM_KEYS": "f1:A", "DM_SAVE": "/trial/save"}):
                    self.assertEqual(env.read_bytes(), original + b"\nDM_KEYS=f1:A\nDM_SAVE=/trial/save\n")
                    raise RuntimeError("simulation")
            self.assertEqual(env.read_bytes(), original)
            env.unlink()
            with benchmark_env(LocalShell(), env, run, {"DM_KEYS": ""}):
                self.assertTrue(env.is_file())
            self.assertFalse(env.exists())


if __name__ == "__main__":
    unittest.main()
