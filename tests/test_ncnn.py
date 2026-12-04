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
from ncnn_backend import digest, load_manifest, postprocess, preprocess, probe, probe_report
from ncnn_tools import calibration_images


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

if __name__=='__main__':unittest.main()
