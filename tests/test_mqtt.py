"""Test MQTT validation, JSON, discovery and switch combinations offline."""
import json
from pathlib import Path
import subprocess
import tempfile

with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "mqtt"
    subprocess.run(["g++", "-std=c++11", "-Wall", "-Wextra", "tests/mqtt.cpp", "-o", exe], check=True)
    result = subprocess.check_output([exe], text=True)
empty, active, old, cached, *entities = map(json.loads, result.splitlines())
assert empty["values"] is None and empty["equipment"] is None and empty["stale"]
assert active["command"]["mode"] == "Boost" and active["equipment"]["electric"]
assert active["values"][2] == 50.3 and not active["command_stale"]
assert empty["hp_hours"] is None and empty["electric_hours"] is None
assert empty["hp_hours_age"] is None and empty["electric_hours_age"] is None
assert cached["hp_hours"] == 9122 and cached["hp_hours_age"] == 800
assert cached["electric_hours"] == 438 and cached["electric_hours_age"] == 801
assert old["stale"] and old["command_stale"]
assert len({item["unique_id"] for item in entities}) == 11
for item in entities:
    assert item["expire_after"] == 720
    assert item["state_topic"] == "/sensors/boiler/state"
    assert item["availability_topic"] == "/sensors/boiler/availability"
print("MQTT validation, payloads and 11 Home Assistant entities OK")
