"""Ask settings contracts: the bridge's WBM1 frame is decoded identically by the firmware decoder, and the
firmware never builds a command that could change the user's Hermes defaults."""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
FIRMWARE = ROOT / "devices/waveshare-esp32-s3-touch-amoled-1-8-v2/firmware"
PLUGIN = ROOT / "plugins/hermes/firmware"
sys.path.insert(0, str(ROOT / "bridge"))

LISTED = {
    "helper": [{"name": "Fast", "arg": "vendor/small-model"}, {"name": "Deep", "arg": "big-model --provider acme"}],
    "coding": [{"name": "Code", "arg": "code-model-1"}],
}


class AskContracts(unittest.TestCase):
    def test_bridge_frame_decodes_the_same_in_the_firmware(self):
        from waveshare_bridge import bots
        with tempfile.TemporaryDirectory() as tmp:
            binary, frame = Path(tmp) / "dump", Path(tmp) / "frame.bin"
            subprocess.run(["cc", "-O1", "-Wall", "-Wextra", "-Werror", f"-I{PLUGIN}", f"-I{FIRMWARE / 'main'}",
                            str(ROOT / "tests/host/ask_models_dump.c"), "-o", str(binary)], check=True)
            frame.write_bytes(bots.encode_models_frame(("helper", "atlas", "coding"), LISTED))
            out = subprocess.run([str(binary), str(frame)], check=True, capture_output=True, text=True).stdout
            self.assertEqual(out.splitlines(), ["helper|Fast|vendor/small-model", "helper|Deep|big-model --provider acme",
                                                "coding|Code|code-model-1"])
            frame.write_bytes(bots.ModelList().frame())   # the default: nothing configured
            self.assertEqual(subprocess.run([str(binary), str(frame)], check=True, capture_output=True, text=True).stdout, "")
            bad = bytearray(bots.encode_models_frame(("helper",), LISTED))
            bad[40] ^= 1
            frame.write_bytes(bytes(bad))
            self.assertEqual(subprocess.run([str(binary), str(frame)]).returncode, 1)

    def test_firmware_never_sends_a_global_or_default_changing_command(self):
        sources = {p.name: p.read_text() for p in [*PLUGIN.glob("*.[ch]"), *(FIRMWARE / "main").glob("*.[ch]")]}
        for name, text in sources.items():
            code = re.sub(r"/\*.*?\*/|//[^\n]*", "", text, flags=re.S)   # comments may explain the rule
            self.assertNotIn("--global", code, name)
            self.assertNotIn("--once", code, name)
        prefs = sources["ask_prefs.h"]
        self.assertIn('"/model %s --session"', prefs)
        self.assertEqual(len(re.findall(r'"/model[ "]', re.sub(r"/\*.*?\*/", "", prefs, flags=re.S))), 2)  # switch and reset

    def test_models_route_is_polled_like_bots_and_tolerates_404(self):
        live = (FIRMWARE / "main/home_live.c").read_text()
        self.assertIn('"/v1/models"', live)
        self.assertIn("ask_models_result", live)
        self.assertIn("ask_models_decode", live)
        prefs = (PLUGIN / "ask_prefs.h").read_text()
        self.assertIn("http == 404", prefs)

    def test_commands_travel_on_the_voice_connection_just_before_the_message(self):
        voice = (PLUGIN / "helper_voice.c").read_text()
        self.assertLess(voice.index("gw_apply_pref(ws, bi"), voice.index("gw_gateway_audio_start_json(rid"))
        self.assertGreater(voice.index("gw_apply_pref(ws, bi"), voice.index('"{\\"type\\":\\"session.new\\"}"'))
        self.assertNotIn("esp_http_client", voice)


if __name__ == "__main__":
    unittest.main()
