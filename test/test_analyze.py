import json
import pathlib
import subprocess
import sys
import tempfile
import unittest

TOOL = pathlib.Path(__file__).resolve().parents[1] / "tools" / "analyze.py"


class AnalyzeTest(unittest.TestCase):
    def run_case(self, obs, policy=None, schema=1):
        with tempfile.TemporaryDirectory() as td:
            root = pathlib.Path(td)
            report = root / "report.jsonl"
            lines = [dict(schema=schema, type="session", session_id=42, coverage="anuncios_legados",
                          received=10, processed=8, malformed=1, dropped=1, evicted=0),
                     dict(schema=schema, type="observation", session_id=42, device_id="selected-1",
                          uuid="180F", source="gatt_read", read_attempted=True,
                          read_ok=True, unpaired=True, att_error=0, value_len=8,
                          truncated=False)]
            lines[1].update(obs)
            report.write_text("\n".join(json.dumps(x) for x in lines) + "\n")
            cmd = [sys.executable, str(TOOL), str(report)]
            if policy is not None:
                path = root / "policy.json"
                path.write_text(json.dumps(policy))
                cmd += ["--policy", str(path)]
            result = subprocess.run(cmd, capture_output=True, text=True, check=True)
            return json.loads(result.stdout)

    def test_missing_policy_stays_inconclusive(self):
        out = self.run_case({})
        self.assertEqual(out["observations"][0]["status"], "inconclusivo")
        self.assertFalse(out["observations"][0]["confirmed"])
        self.assertEqual(out["loss_internal"], 2)

    def test_wrong_session_is_ignored(self):
        policy = {"session_id": 43, "devices": {"selected-1": {
            "uuid": "180F", "sensitive_declared": True, "auth_required": True}}}
        self.assertEqual(self.run_case({}, policy)["observations"][0]["status"], "inconclusivo")

    def test_explicit_policy_makes_candidate(self):
        policy = {"session_id": 42, "devices": {"selected-1": {
            "uuid": "180F", "sensitive_declared": True, "auth_required": True}}}
        out = self.run_case({}, policy)
        self.assertEqual(out["observations"][0]["status"], "candidato")
        self.assertFalse(out["observations"][0]["confirmed"])

    def test_schema_two_still_classifies_unpaired_read(self):
        policy = {"session_id": 42, "devices": {"selected-1": {
            "uuid": "180F", "sensitive_declared": True, "auth_required": True}}}
        out = self.run_case({"value_hex": "0102030405060708"}, policy, schema=2)
        self.assertEqual(out["observations"][0]["status"], "candidato")

    def test_schema_two_paired_read_not_candidate(self):
        policy = {"session_id": 42, "devices": {"selected-1": {
            "uuid": "180F", "sensitive_declared": True, "auth_required": True}}}
        out = self.run_case({"unpaired": False, "security": "bonded"}, policy, schema=2)
        self.assertEqual(out["observations"][0]["status"], "inconclusivo")

    def test_auth_barrier_is_protection(self):
        out = self.run_case({"att_error": 5, "read_ok": False})
        self.assertEqual(out["observations"][0]["status"], "observacao")
        self.assertTrue(out["observations"][0]["protected_read"])


if __name__ == "__main__":
    unittest.main()
