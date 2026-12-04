"""Snapshot inference, camera ownership and lifecycle contracts without real hardware."""
from dataclasses import asdict, replace
import importlib.util
import json
import os
from pathlib import Path
import re
import tempfile
import threading
import unittest
from unittest.mock import patch

import numpy as np
from app import Controller, create_app
from config import ConfigStore, Settings
from performance import apply_manual_profile
from pipeline import Pipeline
from test_product import eventually


class Camera:
    def __init__(self, settings): self.opens=0;self.closed=False
    def open(self): self.opens+=1;self.closed=False
    def read(self): return True,np.full((16,16,3),7,dtype=np.uint8)
    def close(self): self.closed=True


class Detector:
    initialized=0
    def __init__(self, settings): pass
    def initialize(self): type(self).initialized+=1
    def predict(self, frame):
        frame[:]=99
        return frame,[{'label':'knife','confidence':.9,'xyxy':[1,2,3,4]}]


def encode(frame,quality): return b'jpeg'+str(int(frame[0,0,0])).encode()


def runtime(settings=None, detector=Detector):
    settings=settings or replace(Settings(),detection_mode='manual',fps=60)
    source=Camera(settings)
    pipe=Pipeline(settings,source_factory=lambda _:source,detector_factory=detector,encoder=encode)
    pipe.start()
    eventually(lambda:pipe.status()['sequence']>1)
    return pipe,source


class ManualTests(unittest.TestCase):
    def test_live_preview_lazy_load_single_job_snapshot_copy_and_cached_model(self):
        entered,release=threading.Event(),threading.Event()
        class Slow(Detector):
            initialized=0
            def initialize(self):
                type(self).initialized+=1;entered.set();release.wait(2)
        pipe,source=runtime(detector=Slow)
        try:
            self.assertEqual(Slow.initialized,0)
            job=pipe.request_detection()
            self.assertTrue(entered.wait(1))
            initial=pipe.status()['sequence']
            eventually(lambda:pipe.status()['sequence']>initial+2)
            with self.assertRaises(RuntimeError):pipe.request_detection()
            release.set()
            eventually(lambda:pipe.status()['manual']['state']=='completed' and not pipe.status()['manual']['busy'])
            self.assertEqual(Slow.initialized,1)
            self.assertEqual(pipe.detection_result(job['id']),b'jpeg99')
            self.assertEqual(pipe.status()['detections'],[])
            self.assertEqual(pipe.wait_frame(0)[1],b'jpeg7','Live preview must never contain the annotated snapshot')
            self.assertIsNotNone(pipe.status()['manual']['captured_at'])
            self.assertGreaterEqual(pipe.status()['manual']['total_ms'],0)
            second=pipe.request_detection()
            self.assertNotEqual(second['id'],job['id'])
            self.assertIsNone(pipe.detection_result(job['id']))
            eventually(lambda:pipe.status()['manual']['state']=='completed' and not pipe.status()['manual']['busy'])
            self.assertEqual(Slow.initialized,1)
            self.assertEqual(source.opens,1)
        finally:release.set();self.assertTrue(pipe.stop())

    def test_model_error_does_not_stop_preview_or_publish_previous_result(self):
        class Broken(Detector):
            def initialize(self):raise RuntimeError('model unavailable')
        pipe,source=runtime(detector=Broken)
        try:
            job=pipe.request_detection()
            eventually(lambda:pipe.status()['manual']['state']=='error')
            self.assertEqual(pipe.status()['state'],'running')
            self.assertIsNone(pipe.status()['last_error'])
            self.assertIn('model unavailable',pipe.status()['manual']['error'])
            self.assertIsNone(pipe.detection_result(job['id']))
            seq=pipe.status()['sequence'];eventually(lambda:pipe.status()['sequence']>seq+1)
        finally:self.assertTrue(pipe.stop())

    def test_stop_waits_for_job_blocks_new_requests_and_discards_late_completion(self):
        entered,release=threading.Event(),threading.Event()
        class Blocking(Detector):
            def predict(self,frame):entered.set();release.wait(2);return super().predict(frame)
        pipe,source=runtime(detector=Blocking)
        job=pipe.request_detection()
        self.assertTrue(entered.wait(1))
        try:
            self.assertFalse(pipe.stop(timeout=.02))
            self.assertTrue(source.closed)
            with self.assertRaises(RuntimeError):pipe.request_detection()
            self.assertIsNone(pipe.detection_result(job['id']))
        finally:release.set();self.assertTrue(pipe.stop(timeout=1))
        self.assertEqual(pipe.status()['manual']['state'],'cancelled')
        self.assertFalse(any(e['kind']=='detection' for e in pipe.events.snapshot()))
        self.assertEqual(source.opens,1)

    def test_controller_blocks_reset_reconfiguration_and_probe_until_job_finishes(self):
        entered,release=threading.Event(),threading.Event();sources=[]
        class Blocking(Detector):
            def predict(self,frame):entered.set();release.wait(2);return super().predict(frame)
        def factory(settings,events):
            source=Camera(settings);sources.append(source)
            result=Pipeline(settings,events=events,source_factory=lambda _:source,detector_factory=Blocking,encoder=encode)
            stop=result.stop
            result.stop=lambda:stop(timeout=.02)
            return result
        with tempfile.TemporaryDirectory() as folder:
            model=Path(folder)/'best.pt';model.touch()
            store=ConfigStore(Path(folder)/'state')
            store.save(replace(Settings(),model_path=str(model),detection_mode='manual',fps=60))
            controller=Controller(store,factory)
            pipe=controller.runtime
            try:
                eventually(lambda:pipe.status()['sequence']>1)
                job=controller.detect({});self.assertTrue(entered.wait(1))
                with self.assertRaises(RuntimeError):controller.reset()
                with self.assertRaises(RuntimeError):controller.configure(asdict(replace(controller.settings,source='1')))
                with self.assertRaises(RuntimeError):controller.test_camera({'source':'1'})
                self.assertEqual(len(sources),1)
                self.assertIs(controller.runtime,pipe)
                release.set();eventually(lambda:not pipe.status()['manual']['busy'])
                controller.reset()
                self.assertIsNone(controller.detection_result(job['id']))
                self.assertFalse(controller.configured)
            finally:release.set();controller.stop()

    def test_manual_profile_preserves_source_model_confidence_backup_and_bringup(self):
        with tempfile.TemporaryDirectory() as folder:
            store=ConfigStore(Path(folder))
            old=replace(Settings(),source='/dev/video1',model_path='/local/best.pt',confidence=.7)
            store.save(old);original=store.path.read_bytes()
            with self.assertRaises(ValueError):apply_manual_profile(store,apply=True)
            preview=apply_manual_profile(store)
            self.assertFalse(preview['applied'])
            result=apply_manual_profile(store,apply=True,app_stopped=True)
            self.assertEqual(Path(result['backup']).read_bytes(),original)
            configured,settings=store.load()
            self.assertTrue(configured)
            self.assertEqual((settings.source,settings.model_path,settings.confidence),(old.source,old.model_path,old.confidence))
            self.assertEqual((settings.detection_mode,settings.image_size,settings.width,settings.height,settings.fps),('manual',416,640,480,5))
        with tempfile.TemporaryDirectory() as folder:
            store=ConfigStore(Path(folder))
            apply_manual_profile(store,apply=True,app_stopped=True)
            self.assertFalse(store.load()[0])

    def test_mode_validation_and_continuous_request_guard(self):
        for mode in ('automatic',None,True):
            with self.assertRaises(ValueError):Settings.parse({'detection_mode':mode})
        pipe=Pipeline(Settings())
        with self.assertRaises(RuntimeError):pipe.request_detection()

    @unittest.skipUnless(importlib.util.find_spec("flask"), "Flask no instalado")
    def test_http_manual_auth_duplicate_result_identity_and_reset(self):
        entered,release=threading.Event(),threading.Event()
        class Blocking(Detector):
            def predict(self,frame):entered.set();release.wait(2);return super().predict(frame)
        def factory(settings,events):
            return Pipeline(settings,events=events,source_factory=Camera,detector_factory=Blocking,encoder=encode)
        with tempfile.TemporaryDirectory() as folder,patch.dict(os.environ,{'HOST':'127.0.0.1'}):
            model=Path(folder)/'best.pt';model.touch()
            store=ConfigStore(Path(folder)/'state')
            store.save(replace(Settings(),model_path=str(model),detection_mode='manual',fps=60))
            app=create_app(store,factory,host='127.0.0.1');client=app.test_client()
            token=re.search(r'const setupToken="([^"]+)"',client.get('/').get_data(as_text=True))[1]
            headers={'X-Setup-Token':token};controller=app.extensions['controller']
            try:
                eventually(lambda:controller.runtime.status()['sequence']>1)
                self.assertEqual(client.post('/detect',json={}).status_code,403)
                self.assertEqual(client.post('/detect',json=[],headers=headers).status_code,400)
                accepted=client.post('/detect',json={},headers=headers)
                self.assertEqual(accepted.status_code,202)
                self.assertTrue(entered.wait(1))
                self.assertEqual(client.post('/detect',json={},headers=headers).status_code,409)
                job_id=accepted.json['id']
                self.assertEqual(client.get('/detection-result.jpg?id='+job_id).status_code,404)
                release.set();eventually(lambda:controller.runtime.status()['manual']['state']=='completed')
                result=client.get('/detection-result.jpg?id='+job_id)
                self.assertEqual(result.status_code,200);self.assertEqual(result.data,b'jpeg99')
                self.assertEqual(client.get('/detection-result.jpg?id=old').status_code,404)
                self.assertEqual(client.post('/factory-reset',json={'confirm':'RESET'},headers=headers).status_code,200)
                self.assertEqual(client.get('/detection-result.jpg?id='+job_id).status_code,404)
            finally:release.set();controller.stop()

if __name__=='__main__':unittest.main()
