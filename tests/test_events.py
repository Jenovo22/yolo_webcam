"""SSE ordering, wakeups, shutdown and early inference signals without hardware."""
import json
import threading
import unittest
from dataclasses import replace

from config import Settings
from pipeline import Events, Pipeline
from test_product import FakeDetector, FakeSource, eventually


def data(packet):
    return json.loads(next(line[6:] for line in packet.splitlines() if line.startswith("data: ")))


class EventBusTests(unittest.TestCase):
    def test_first_subscription_skips_history_without_losing_event_before_first_yield(self):
        events = Events()
        old = events.add("detection", "old", detections=[])
        stream = events.stream()
        new = events.add("detection", "new", detections=[])
        self.assertEqual(data(next(stream))["cursor"], old["id"])
        signal = data(next(stream))
        self.assertEqual(signal["id"], new["id"])
        self.assertFalse(signal["replayed"])
        stream.close()

    def test_reconnect_backfill_is_ordered_and_marked_inaudible(self):
        events = Events()
        first = events.add("test", "one")
        second = events.add("test", "two")
        stream = events.stream(first["id"])
        third = events.add("test", "three")
        next(stream)
        backlog, live = data(next(stream)), data(next(stream))
        self.assertEqual(backlog["id"], second["id"])
        self.assertTrue(backlog["replayed"])
        self.assertEqual(live["id"], third["id"])
        self.assertFalse(live["replayed"])
        stream.close()

    def test_condition_wakes_and_shutdown_releases_idle_consumer(self):
        events = Events()
        stream = events.stream(heartbeat=60)
        next(stream)
        received = []
        reader = threading.Thread(target=lambda: received.append(next(stream)))
        reader.start()
        events.add("test", "wake")
        reader.join(1)
        self.assertFalse(reader.is_alive())
        self.assertEqual(data(received[0])["message"], "wake")
        closed = []
        def wait_closed():
            try:
                next(stream)
            except StopIteration:
                closed.append(True)
        reader = threading.Thread(target=wait_closed)
        reader.start()
        events.close()
        reader.join(1)
        self.assertFalse(reader.is_alive())
        self.assertEqual(closed, [True])

    def test_retention_gap_clear_and_old_epoch_resynchronize(self):
        events = Events(2)
        first = events.add("test", "one")
        stream = events.stream()
        next(stream)
        for index in range(3):
            events.add("test", str(index))
        self.assertEqual(data(next(stream))["reason"], "buffer_gap")
        stream.close()
        resumed = events.stream(first["id"])
        self.assertTrue(data(next(resumed))["reset"])
        resumed.close()
        events.clear()
        fresh = events.add("factory_reset", "reset")
        self.assertGreater(fresh["sequence"], first["sequence"])
        wrong_epoch = events.stream("old-process:1")
        self.assertTrue(data(next(wrong_epoch))["reset"])
        wrong_epoch.close()

    def test_keepalive_has_no_signal_or_history(self):
        events = Events()
        stream = events.stream(heartbeat=.001)
        next(stream)
        self.assertEqual(next(stream), ": keepalive\n\n")
        stream.close()

    def test_detection_signal_precedes_blocked_jpeg(self):
        events, entered, release = Events(), threading.Event(), threading.Event()
        class Positive(FakeDetector):
            def predict(self, frame):
                return frame, [{"label": "knife", "confidence": .9, "xyxy": [0, 0, 1, 1]}]
        def encoder(frame, quality):
            entered.set()
            release.wait(2)
            return b"jpeg"
        pipeline = Pipeline(Settings(), events=events, source_factory=FakeSource,
                            detector_factory=Positive, encoder=encoder)
        pipeline.start()
        try:
            self.assertTrue(entered.wait(1))
            detections = [event for event in events.snapshot() if event["kind"] == "detection"]
            self.assertEqual(len(detections), 1)
            self.assertEqual(pipeline.status()["sequence"], 0, "JPEG has not completed")
            self.assertEqual(detections[0]["frame_sequence"], 1)
        finally:
            release.set()
            pipeline.stop()

    def test_signals_are_class_transitions_not_per_frame(self):
        class Frames(FakeSource):
            def read(self):
                self.reads += 1
                return (True, self.reads) if self.reads <= 5 else (False, None)
        class Classes(FakeDetector):
            def predict(self, frame):
                label = "knife" if frame <= 2 else "pistol" if frame == 3 else None
                return frame, [{"label": label, "confidence": .9}] if label else []
        pipeline = Pipeline(replace(Settings(), source_kind="video", fps=60), source_factory=Frames,
                            detector_factory=Classes, encoder=lambda frame, quality: b"jpeg")
        pipeline.start()
        eventually(lambda: pipeline.status()["state"] == "completed")
        signals = list(reversed([item for item in pipeline.events.snapshot() if item["kind"] in {"detection", "detection_clear"}]))
        self.assertEqual([item["classes"] for item in signals], [["knife"], ["pistol"], []])
        self.assertEqual([item["frame_sequence"] for item in signals], [1, 3, 4])
        pipeline.stop()
