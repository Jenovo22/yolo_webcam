"""HTTP contracts; skipped explicitly when Flask is not installed."""
import importlib.util
import os
import re
import tempfile
import unittest
from dataclasses import asdict, replace
from pathlib import Path
from unittest.mock import patch
from app import create_app
from config import ConfigStore, Settings


class FakeRuntime:
    def __init__(self, settings, events):
        self.started = False
    def start(self):
        self.started = True
    def stop(self):
        return True
    def status(self):
        return {"state": "completed", "sequence": 1, "detections": [], "metrics": {}}
    def wait_frame(self, after):
        return (1, b"jpeg") if after == 0 else None


@unittest.skipUnless(importlib.util.find_spec("flask"), "Flask no instalado")
class WebTests(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.root = Path(self.directory.name)
        self.model = self.root / "model.pt"
        self.model.touch()
        self.environment = patch.dict(os.environ, {"HOST": "127.0.0.1"})
        self.environment.start()
        self.app = create_app(ConfigStore(self.root / "state"), FakeRuntime, host="127.0.0.1")
        self.client = self.app.test_client()
        html = self.client.get("/").get_data(as_text=True)
        self.token = re.search(r'const setupToken="([^"]+)"', html)[1]
        self.headers = {"X-Setup-Token": self.token}

    def tearDown(self):
        self.app.extensions["controller"].stop()
        self.environment.stop()
        self.directory.cleanup()

    def test_setup_http_reset_and_return_to_setup(self):
        self.assertEqual(self.client.get("/status").json["state"], "needs_setup")
        self.assertEqual(self.client.get("/video_feed").status_code, 409)
        values = asdict(replace(Settings(), model_path=str(self.model)))
        self.assertEqual(self.client.post("/configure", json=values).status_code, 403)
        self.assertEqual(self.client.post("/configure", json=values, headers=self.headers).status_code, 200)
        self.assertIn(b"Content-Type: image/jpeg", self.client.get("/video_feed").data)
        self.assertEqual(self.client.post("/factory-reset", json={}, headers=self.headers).status_code, 400)
        self.assertEqual(self.client.post("/factory-reset", json={"confirm": "RESET"}, headers=self.headers).status_code, 200)
        self.assertFalse(self.client.get("/status").json["configured"])
        self.assertEqual(self.client.get("/factory-reset").status_code, 405)

    def test_local_mutation_rejects_nonlocal_origin_and_host(self):
        self.assertEqual(self.client.get("/", headers={"Host": "attacker.example"}).status_code, 403)
        response = self.client.post("/factory-reset", json={"confirm": "RESET"}, headers=self.headers,
            environ_overrides={"REMOTE_ADDR": "192.0.2.1"})
        self.assertEqual(response.status_code, 403)

    def test_camera_probe_endpoint_protection_and_restoration(self):
        controller = self.app.extensions["controller"]
        controller.probe_runner = lambda source, width, height: {"ok": True, "name": "Mock USB", "device": source,
            "state": "ready", "resolution": {"width": width, "height": height}, "error": None}
        self.assertEqual(self.client.get("/camera-test").status_code, 405)
        self.assertEqual(self.client.post("/camera-test", json={"source": "0"}).status_code, 403)
        invalid = self.client.post("/camera-test", json={"source": "/etc/passwd"}, headers=self.headers)
        self.assertEqual(invalid.status_code, 400)
        values = asdict(replace(Settings(), model_path=str(self.model)))
        self.client.post("/configure", json=values, headers=self.headers)
        response = self.client.post("/camera-test", json={"source": "1", "width": 320, "height": 240}, headers=self.headers)
        self.assertEqual(response.status_code, 200)
        self.assertTrue(response.json["runtime_restored"])
        self.assertFalse(response.json["selection_saved"])
        self.assertEqual(controller.settings.source, "0")
        self.assertEqual(self.client.post("/camera-test", json={"source": "1"}, headers=self.headers).status_code, 409)

    def test_camera_failure_endpoint_preserves_bringup_and_reset(self):
        controller = self.app.extensions["controller"]
        controller.probe_runner = lambda *args: {"ok": False, "device": "1", "error": "timeout", "state": "error"}
        self.client.post("/configure", json=asdict(replace(Settings(), model_path=str(self.model))), headers=self.headers)
        result = self.client.post("/camera-test", json={"source": "1"}, headers=self.headers)
        self.assertEqual(result.status_code, 422)
        self.assertTrue(result.json["runtime_restored"])
        self.assertTrue(self.client.get("/status").json["configured"])
        self.assertEqual(self.client.post("/factory-reset", json={"confirm": "RESET"}, headers=self.headers).status_code, 200)
        self.assertEqual(self.client.get("/status").json["state"], "needs_setup")

    def test_camera_discovery_and_project_render_do_not_probe(self):
        controller = self.app.extensions["controller"]
        with patch("app.enumerate_cameras", return_value=[{"device": "/dev/video0", "name": "Mock USB"}]), patch.object(controller, "test_camera") as probe:
            result = self.client.get("/cameras")
            self.assertFalse(result.json["opens_devices"])
            self.assertEqual(result.json["cameras"][0]["name"], "Mock USB")
            page = self.client.get("/project")
            self.assertEqual(page.status_code, 200)
            self.assertNotIn(b"sound-toggle", page.data)
            self.assertNotIn(b"video_feed", page.data)
            self.assertNotIn(b"alerts.js", page.data)
            self.assertIn(b'aria-current="page">Proyecto', page.data)
            operation = self.client.get("/")
            self.assertIn(b"sound-toggle", operation.data)
            self.assertIn(b'aria-current="page">C', operation.data)
            self.assertNotIn(b'id="configuration"', page.data)
            probe.assert_not_called()

    def test_sse_is_live_read_only_and_closes_without_runtime(self):
        controller = self.app.extensions["controller"]
        controller.events.add("test", "history must not replay")
        response = self.client.get("/events", buffered=False)
        self.assertEqual(response.status_code, 200)
        self.assertIn("text/event-stream", response.content_type)
        self.assertEqual(response.headers["X-Accel-Buffering"], "no")
        iterator = response.iter_encoded()
        self.assertIn(b"event: ready", next(iterator))
        controller.events.add("detection", "live", detections=[])
        packet = next(iterator)
        self.assertIn(b"event: signal", packet)
        self.assertNotIn(b"history must not replay", packet)
        controller.stop()
        with self.assertRaises(StopIteration):
            next(iterator)
        response.close()

    def test_operator_guide_matches_manual_and_precedes_requirements(self):
        import html
        from config import BASE_DIR
        from project_catalog import OPERATOR_GUIDE, OPERATOR_STATES, OPERATOR_HELP
        manual = (BASE_DIR / "docs/user_manual.md").read_text()
        page = html.unescape(self.client.get("/project").get_data(as_text=True))
        self.assertLess(page.index('id="quickstart-heading"'), page.index('id="CTX-01"'))
        for title, text in (*OPERATOR_GUIDE, *OPERATOR_STATES, *OPERATOR_HELP):
            with self.subTest(title=title):
                self.assertIn(title, manual)
                self.assertIn(text, manual)
                self.assertIn(title, page)
                self.assertIn(text, page)
        self.assertIn('/documents/manual', page)
        self.assertIn('/documents/index', page)
        self.assertNotIn('<form', page)
        self.assertNotIn('camera-test', page)

    def test_document_routes_are_fixed_allowlisted_text_only(self):
        from config import BASE_DIR
        names = {"index": "README.md", "manual": "user_manual.md", "requirements": "requirements.md",
                 "verification": "verification_matrix.md", "system": "system_description.md",
                 "architecture": "architecture.md", "team": "team_contributions.md", "ai": "ai_usage.md",
                 "history": "history/documentacion-inicial.md"}
        for key, filename in names.items():
            with self.subTest(key=key):
                result = self.client.get('/documents/' + key)
                self.assertEqual(result.status_code, 200)
                self.assertTrue(result.content_type.startswith('text/plain'))
                self.assertEqual(result.headers['X-Content-Type-Options'], 'nosniff')
                self.assertEqual(result.get_data(), (BASE_DIR / 'docs' / filename).read_bytes())
                result.close()
        for path in ['/documents/config.py', '/documents/../config.py', '/documents/manual/other', '/documents/manual?path=/etc/passwd']:
            self.assertEqual(self.client.get(path).status_code, 404)
        self.assertEqual(self.client.post('/documents/manual', json={}, headers=self.headers).status_code, 405)

    def test_document_route_rejects_symlink_outside_docs(self):
        docs = self.root / 'docs'
        docs.mkdir()
        secret = self.root / 'private.txt'
        secret.write_text('must not be served')
        (docs / 'user_manual.md').symlink_to(secret)
        with patch('app.BASE_DIR', self.root):
            self.assertEqual(self.client.get('/documents/manual').status_code, 404)

    def test_external_bind_requires_auth_and_disables_setup(self):
        with patch.dict(os.environ, {"DASHBOARD_USERNAME": "", "DASHBOARD_PASSWORD": ""}):
            with self.assertRaises(ValueError):
                create_app(ConfigStore(self.root / "remote"), FakeRuntime, host="0.0.0.0")
        with patch.dict(os.environ, {"DASHBOARD_USERNAME": "operator", "DASHBOARD_PASSWORD": "test-password"}):
            external = create_app(ConfigStore(self.root / "remote"), FakeRuntime, host="0.0.0.0")
        client = external.test_client()
        self.assertEqual(client.get("/status").status_code, 401)
        self.assertEqual(client.get("/events").status_code, 401)
        self.assertEqual(client.get("/documents/manual").status_code, 401)
        import base64
        headers = {"Authorization": "Basic " + base64.b64encode(b"operator:test-password").decode()}
        self.assertEqual(client.get("/status", headers=headers).status_code, 200)
        document = client.get("/documents/manual", headers=headers)
        self.assertEqual(document.status_code, 200)
        document.close()
        self.assertEqual(client.post("/configure", json={}, headers=headers).status_code, 403)
        self.assertEqual(client.post("/camera-test", json={"source": "0"}, headers=headers).status_code, 403)
        external.extensions["controller"].stop()


if __name__ == "__main__":
    unittest.main()
