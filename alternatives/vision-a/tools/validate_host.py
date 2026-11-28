#!/usr/bin/env python3
"""Repeat deterministic static inference checks. Does not test camera or target device."""
import json
from pathlib import Path
import platform
import subprocess
from PIL import Image

root = Path(__file__).resolve().parents[1]
build = root / 'build'
fixture = build / 'portrait.ppm'
if not fixture.exists():
    raise SystemExit('Run python3 tools/host_fixture.py first (explicit public fixture download).')
image = Image.open(fixture).convert('RGB')
double = Image.new('RGB', (image.width * 2, image.height))
double.paste(image, (0, 0))
double.paste(image, (image.width, 0))
fixtures = {
    'portrait': (image, 0, 0),
    'blank': (Image.new('RGB', image.size), 0, 0),
    'rotated90': (image.transpose(Image.Transpose.ROTATE_270), 270, 0),
    'mirrored': (image.transpose(Image.Transpose.FLIP_LEFT_RIGHT), 0, 1),
    'two_faces': (double, 0, 0),
}
models = root / 'entry/src/main/resources/rawfile/models'
results = {}
landmarks = {}
for name, (im, rotation, mirror) in fixtures.items():
    path = build / ('smoke_' + name + '.ppm')
    im.save(path)
    command = [str(build / 'motionaccess_infer'), str(models / 'face_detection_short_range.ms'),
               str(models / 'face_landmark.ms'), str(path), '30', str(rotation), str(mirror)]
    run = subprocess.run(command, text=True, capture_output=True, timeout=60, check=True)
    data = json.loads(run.stdout)
    landmarks[name] = data.pop('landmarks')
    results[name] = data
    if name in ('blank', 'two_faces'):
        assert not data['present'], name
    else:
        assert data['present'] and len(landmarks[name]) == 468 and data['features']['valid'], name
reference = landmarks['portrait']
errors = {}
for name in ('rotated90', 'mirrored'):
    error = max(abs(a - b) for p, q in zip(reference, landmarks[name]) for a, b in zip(p, q))
    assert error < 0.1, (name, error)
    errors[name + '_max_coordinate_error_pixels'] = error
for name, detector, landmark in [
    ('missing_model', models / 'missing.ms', models / 'face_landmark.ms'),
    ('wrong_input_shape', models / 'face_landmark.ms', models / 'face_landmark.ms'),
]:
    run = subprocess.run([str(build / 'motionaccess_infer'), str(detector), str(landmark), str(fixture), '1'],
                         text=True, capture_output=True, timeout=30)
    assert run.returncode == 1, (name, run.returncode, run.stderr)
    results[name] = {'exitCode': run.returncode, 'errorReported': True}
metrics = {'host': {'system': platform.system(), 'machine': platform.machine()},
           'fixtures': results, 'orientationChecks': errors, 'targetDeviceTested': False}
output = build / 'static_smoke_metrics.json'
output.write_text(json.dumps(metrics, indent=2) + '\n')
print(json.dumps(metrics, indent=2))
