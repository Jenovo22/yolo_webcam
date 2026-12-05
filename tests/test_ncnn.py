"""Native backend guards and real preprocessing/NMS; no camera or ncnn needed."""
import json
import contextlib
import io
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import numpy as np
import socket
import time
import urllib.request
from ncnn_backend import NativeRuntime, digest, load_manifest, postprocess, preprocess, probe, probe_report
from ncnn_tools import calibration_images

HOST_BRIDGE = Path(__file__).resolve().parent.parent / '.runtime/native-build/bridge-host/liblinux_cam_ncnn.so'
HOST_DAEMON = Path(__file__).resolve().parent.parent / '.runtime/native-build/bridge-host/linux_cam_daemon'
MODEL_160_FP32 = Path(__file__).resolve().parent.parent / 'models/ncnn160-fp32'
MODEL_160X128_FP32 = Path(__file__).resolve().parent.parent / 'models/ncnn160x128-fp32'


class NCNNTests(unittest.TestCase):
    def manifest(self, directory):
        (directory/'model.param').write_text('test')
        (directory/'model.bin').write_bytes(b'weights')
        value={'version':1,'format':'yolov8-decoded-ncnn','input_size':160,'names':['knife','pistol'],
               'precision':'fp32','param':'model.param','bin':'model.bin','input_blob':'in0','output_blob':'out0',
               'sha256':{'param':digest(directory/'model.param'),'bin':digest(directory/'model.bin')}}
        (directory/'manifest.json').write_text(json.dumps(value))
        return value

    def test_manifest_checks_hashes_classes_and_fixed_stride_shape(self):
        with tempfile.TemporaryDirectory() as folder:
            directory=Path(folder)
            value=self.manifest(directory)
            self.assertEqual(load_manifest(directory)[1]['input_size'],160)
            (directory/'model.bin').write_bytes(b'changed')
            with self.assertRaises(ValueError):load_manifest(directory)
            value=self.manifest(directory);value['input_size']=161
            (directory/'manifest.json').write_text(json.dumps(value))
            with self.assertRaises(ValueError):load_manifest(directory)
            value=self.manifest(directory);value['names']=['pistol','knife']
            (directory/'manifest.json').write_text(json.dumps(value))
            with self.assertRaises(ValueError):load_manifest(directory)

    def test_rectangular_manifest_validation_and_square_compat(self):
        with tempfile.TemporaryDirectory() as folder:
            directory=Path(folder)
            value=self.manifest(directory)
            value['input_size']=160; value['input_width']=160; value['input_height']=128
            (directory/'manifest.json').write_text(json.dumps(value))
            loaded=load_manifest(directory)[1]
            self.assertEqual((loaded['input_width'], loaded['input_height']), (160, 128))
            value['input_size']=128
            (directory/'manifest.json').write_text(json.dumps(value))
            with self.assertRaises(ValueError): load_manifest(directory)

    def test_manifest_rejects_path_traversal(self):
        with tempfile.TemporaryDirectory() as folder:
            directory=Path(folder);value=self.manifest(directory);value['bin']='../outside.bin'
            (directory/'manifest.json').write_text(json.dumps(value))
            with self.assertRaises(ValueError):load_manifest(directory)

    def test_letterbox_preserves_aspect_rgb_normalization_and_original(self):
        frame=np.zeros((240,320,3),dtype=np.uint8);frame[:,:,0]=255
        tensor, transform=preprocess(frame,160)
        self.assertEqual(tensor.shape,(3,160,160))
        self.assertTrue(tensor.flags.c_contiguous)
        self.assertEqual(transform,(0.5,0,20,320,240))
        np.testing.assert_allclose(tensor[:,0,0],np.full(3,114/255),atol=1e-7)
        np.testing.assert_allclose(tensor[:,80,80],[0,0,1],atol=1e-7)
        self.assertEqual(frame[0,0,0],255)

    def test_rectangular_letterbox_160x128_and_postprocess(self):
        frame=np.zeros((240,320,3),dtype=np.uint8);frame[:,:,0]=255
        tensor, transform=preprocess(frame,(160,128))
        self.assertEqual(tensor.shape,(3,128,160))
        self.assertTrue(tensor.flags.c_contiguous)
        self.assertEqual(transform,(0.5,0,4,320,240))
        np.testing.assert_allclose(tensor[:,0,0],np.full(3,114/255),atol=1e-7)
        np.testing.assert_allclose(tensor[:,64,80],[0,0,1],atol=1e-7)
        raw=np.array([[80],[64],[40],[40],[0.9],[0.1]],dtype=np.float32)
        result=postprocess(raw,transform,0.5)
        self.assertEqual(len(result),1)
        self.assertEqual(result[0]['label'],'knife')
        np.testing.assert_allclose(result[0]['xyxy'],[120,80,200,160])

    def test_nms_is_class_aware_and_restores_original_coordinates(self):
        raw=np.array([[80,80,80],[80,80,80],[40,40,40],[40,40,40],
                      [.9,.8,.1],[.1,.1,.95]],dtype=np.float32)
        result=postprocess(raw,(.5,0,20,320,240),.5)
        self.assertEqual([x['label'] for x in result],['pistol','knife'])
        for item in result:np.testing.assert_allclose(item['xyxy'],[120,80,200,160])

    def test_invalid_or_empty_outputs_do_not_fabricate_boxes(self):
        self.assertEqual(postprocess(np.zeros((6,525),np.float32),(1,0,0,160,160),.5),[])
        with self.assertRaises(ValueError):postprocess(np.full((6,2),np.nan),(1,0,0,160,160),.5)
        with self.assertRaises(ValueError):preprocess(np.zeros((2,2),np.uint8),160)

    def test_sigill_probe_fails_with_actionable_error(self):
        with patch('ncnn_backend.subprocess.run',return_value=subprocess.CompletedProcess([], -4, '', '')):
            with self.assertRaisesRegex(RuntimeError,'SIGILL'):probe('/model','/library.so')

    def test_public_probe_returns_signal_json_without_numpy_in_parent(self):
        from ncnn_tools import main
        child = subprocess.CompletedProcess([], -4, '', 'stage: numpy-import\n')
        output = io.StringIO()
        with patch('ncnn_backend.subprocess.run', return_value=child) as run, \
             patch.dict('sys.modules', {'numpy': None}), contextlib.redirect_stdout(output):
            status = main(['probe', '--model-dir', '/model', '--library', '/library.so'])
        self.assertEqual(status, 1)
        result = json.loads(output.getvalue())
        self.assertFalse(result['ok'])
        self.assertEqual(result['signal'], 'SIGILL')
        self.assertIn('numpy-import', result['stderr_tail'])
        self.assertIn('--worker', run.call_args.args[0])
        self.assertNotIn('bloqueo de RVV confirmado', result['error'])

    def test_probe_timeout_returns_structured_failure(self):
        with patch('ncnn_backend.subprocess.run', side_effect=subprocess.TimeoutExpired('probe',120)):
            result = probe_report('/model','/library.so')
        self.assertFalse(result['ok'])
        self.assertIsNone(result['signal'])
        self.assertIn('Timeout',result['error'])

    def test_native_detector_reports_scalar_library_target_without_vector_claim(self):
        from config import Settings
        from ncnn_backend import NativeDetector
        from types import SimpleNamespace
        runtime = SimpleNamespace(lib=SimpleNamespace(lc_ncnn_target=lambda:b'riscv64-scalar'))
        with patch.dict(os.environ,{'NCNN_MODEL_DIR':'/scalar-model','NCNN_LIBRARY':'/scalar-library.so'}), \
             patch('ncnn_backend.load_manifest',return_value=(Path('/scalar-model'),{'input_size':160,'precision':'fp32'})), \
             patch('ncnn_backend.probe',return_value={'ok':True}), \
             patch('ncnn_backend.NativeRuntime',return_value=runtime):
            detector=NativeDetector(Settings(image_size=160),lambda frame,boxes:frame)
            detector.initialize()
        self.assertEqual(detector.description['target'],'riscv64-scalar')
        self.assertEqual(detector.description['precision'],'fp32')

    def test_diagnose_keeps_import_and_native_failures_separate(self):
        from ncnn_tools import diagnose_system
        with patch('ncnn_tools.isolated_import',side_effect=[{'ok':True,'version':'test'},
                                                           {'ok':False,'signal':'SIGILL'}]), \
             patch('ncnn_backend.probe_report',return_value={'ok':False,'signal':'SIGILL'}):
            result=diagnose_system('/model','/library.so')
        self.assertFalse(result['ok'])
        self.assertTrue(result['imports']['numpy']['ok'])
        self.assertFalse(result['imports']['cv2']['ok'])
        self.assertEqual(result['native']['signal'],'SIGILL')
        self.assertIn('no confirma',result['scope'])

    def test_calibration_requires_real_image_files_before_output(self):
        with tempfile.TemporaryDirectory() as folder:
            directory=Path(folder)
            with self.assertRaisesRegex(ValueError,'al menos'):calibration_images(directory)
            for index in range(30):(directory/f'{index}.jpg').touch()
            self.assertEqual(len(calibration_images(directory)),30)

    def test_ncnn_dispatch_never_initializes_torch_loader(self):
        from config import Settings
        from inference import Detector
        from types import SimpleNamespace
        fake=SimpleNamespace(initialize=lambda:None,description={'name':'ncnn','precision':'fp32'},
                             predict=lambda frame:(frame,[]))
        with patch.dict(os.environ,{'LINUX_CAM_BACKEND':'ncnn'}), \
             patch('ncnn_backend.NativeDetector',return_value=fake):
            detector=Detector(Settings(model_path='/does/not/exist.pt'))
            detector.initialize()
            self.assertEqual(detector.backend_info['name'],'ncnn')
            self.assertEqual(detector.predict('frame'),('frame',[]))

    @unittest.skipUnless(HOST_BRIDGE.is_file() and MODEL_160X128_FP32.is_dir(), 'Host bridge or 160x128 model absent')
    def test_host_native_runtime_rectangular_160x128(self):
        runtime=NativeRuntime(MODEL_160X128_FP32,HOST_BRIDGE,threads=1)
        try:
            self.assertEqual((runtime.width,runtime.height),(160,128))
            frame=np.zeros((240,320,3),dtype=np.uint8)
            tensor,transform=preprocess(frame,(runtime.width,runtime.height))
            raw=runtime.infer(tensor)
            self.assertEqual(raw.shape,(6,420))
            self.assertTrue(np.isfinite(raw).all())
            self.assertEqual(postprocess(raw,transform,0.5),[])
        finally:
            runtime.close()

    @unittest.skipUnless(HOST_DAEMON.is_file() and MODEL_160X128_FP32.is_dir(), 'Host daemon or 160x128 model absent')
    def test_host_daemon_probe_benchmark_and_serve_synthetic(self):
        probe_res=subprocess.run([str(HOST_DAEMON),'probe','--model-dir',str(MODEL_160X128_FP32)],
                                 capture_output=True,text=True,check=True)
        probe_json=json.loads(probe_res.stdout)
        self.assertTrue(probe_json['ok'])
        self.assertEqual(probe_json['model']['input_width'],160)
        self.assertEqual(probe_json['model']['input_height'],128)

        isa_res=subprocess.run([str(HOST_DAEMON),'probe-isa','--model-dir',str(MODEL_160X128_FP32)],
                               capture_output=True,text=True,check=True)
        isa_json=json.loads(isa_res.stdout)
        self.assertTrue(isa_json['ok'])
        self.assertTrue(isa_json['isa_probes']['baseline']['ok'])

        bench_res=subprocess.run([str(HOST_DAEMON),'benchmark','--model-dir',str(MODEL_160X128_FP32),
                                  '--runs','3','--warmup','1'],capture_output=True,text=True,check=True)
        bench_json=json.loads(bench_res.stdout)
        self.assertEqual((bench_json['input_width'],bench_json['input_height']),(160,128))
        self.assertGreater(bench_json['rss_kb'],0)
        self.assertGreater(bench_json['median_ms'],0)

        with socket.socket() as sock:
            sock.bind(('127.0.0.1',0))
            port=sock.getsockname()[1]

        proc=subprocess.Popen([str(HOST_DAEMON),'serve','--model-dir',str(MODEL_160X128_FP32),
                               '--synthetic','--fps','10','--motion-threshold','4.0',
                               '--host','127.0.0.1','--port',str(port)],
                              stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
        try:
            deadline=time.monotonic()+10.0
            status=None
            while time.monotonic()<deadline:
                try:
                    with urllib.request.urlopen(f'http://127.0.0.1:{port}/health',timeout=1) as r:
                        if json.loads(r.read())=={'ok':True}:
                            break
                except OSError:
                    time.sleep(0.05)
            else:
                self.fail('linux_cam_daemon did not become healthy')

            time.sleep(0.6)
            with urllib.request.urlopen(f'http://127.0.0.1:{port}/status',timeout=2) as r:
                status=json.loads(r.read())
            self.assertEqual(status['state'],'running')
            self.assertGreater(status['metrics']['frames_captured'],2)
            self.assertGreater(status['metrics']['frames_skipped_motion'],0)

            with urllib.request.urlopen(f'http://127.0.0.1:{port}/events',timeout=2) as r:
                lines=[r.readline().decode('utf-8',errors='replace') for _ in range(3)]
            self.assertIn('event: ready',''.join(lines))

            with urllib.request.urlopen(f'http://127.0.0.1:{port}/video_feed',timeout=3) as r:
                buf=b''
                while b'\xff\xd9' not in buf and len(buf)<200000:
                    part=r.read(4096)
                    if not part:
                        break
                    buf+=part
            start=buf.find(b'\xff\xd8')
            end=buf.find(b'\xff\xd9',start+2) if start!=-1 else -1
            self.assertNotEqual(start,-1)
            self.assertNotEqual(end,-1)
        finally:
            proc.terminate()
            exit_code=proc.wait(timeout=10)
        self.assertEqual(exit_code,0)

if __name__=='__main__':unittest.main()
