"""A Thinking / Model setting never costs the spoken message: the real helper_voice.c against a scripted Hermes
gateway (voice_settings_harness.c) that answers, refuses, stays silent, asks back, drops the line or answers late,
and against recordings of a real one that is still busy with older messages (gateway_traces.h)."""
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
FIRMWARE = ROOT / "devices/waveshare-esp32-s3-touch-amoled-1-8-v2/firmware"


class VoiceSettings(unittest.TestCase):
    def test_the_message_is_always_delivered_once(self):
        with tempfile.TemporaryDirectory() as tmp:
            binary = Path(tmp) / "voice"
            subprocess.run(["cc", "-std=gnu11", "-O1", "-g", "-w", "-fsanitize=address,undefined",
                            "-fno-sanitize-recover=undefined", f"-I{ROOT / 'tests/host/esp_stubs'}",
                            f"-I{FIRMWARE / 'main'}", f"-I{ROOT / 'plugins/hermes/firmware'}",
                            f"-I{ROOT / 'plugins/home_assistant/firmware'}", f"-I{FIRMWARE / 'components/qrcodegen'}",
                            str(ROOT / "tests/host/voice_settings_harness.c"),
                            str(FIRMWARE / "components/qrcodegen/qrcodegen.c"), "-lm", "-o", str(binary)], check=True)
            run = subprocess.run([str(binary)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            self.assertEqual(sum(line.startswith("ok ") for line in run.stdout.splitlines()), 22, run.stdout)
            self.assertNotIn("LOST", run.stdout)
            self.assertEqual(sum(line.startswith("stop ") for line in run.stdout.splitlines()), 5, run.stdout)
            self.assertEqual(sum(": sent=1 state=" in line for line in run.stdout.splitlines()), 22, run.stdout)
            self.assertEqual(sum(line.startswith("case (") for line in run.stdout.splitlines()), 47, run.stdout)
            self.assertEqual(sum(line.startswith("list (") for line in run.stdout.splitlines()), 1, run.stdout)
            recorded = (ROOT / "tests/host/gateway_traces.h").read_text().count("sizeof *trace_")
            self.assertGreater(recorded, 20)
            self.assertEqual(sum(line.startswith("recorded (") for line in run.stdout.splitlines()), 2 * recorded, run.stdout)


if __name__ == "__main__":
    unittest.main()
