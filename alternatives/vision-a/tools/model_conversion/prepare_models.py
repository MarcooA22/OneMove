#!/usr/bin/env python3
"""Development only: verify source assets and convert with an explicit converter binary."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import urllib.request

ROOT = Path(__file__).resolve().parents[2]
MODELS = ROOT / 'entry/src/main/resources/rawfile/models'
SOURCES = {
    'face_detection_short_range.tflite': '3bc182eb9f33925d9e58b5c8d59308a760f4adea8f282370e428c51212c26633',
    'face_landmark.tflite': '1055cb9d4a9ca8b8c688902a3a5194311138ba256bcc94e336d8373a5f30c814',
}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--converter', type=Path, help='Path to MindSpore Lite 2.1.0 converter_lite')
    parser.add_argument('--download', action='store_true', help='Fetch missing originals from official MediaPipe assets')
    args = parser.parse_args()
    MODELS.mkdir(parents=True, exist_ok=True)
    for name, expected in SOURCES.items():
        path = MODELS / name
        if not path.exists() and args.download:
            with urllib.request.urlopen('https://storage.googleapis.com/mediapipe-assets/' + name, timeout=60) as response:
                data = response.read()
            if hashlib.sha256(data).hexdigest() != expected:
                raise RuntimeError('Downloaded source checksum mismatch: ' + name)
            path.write_bytes(data)
        if not path.exists() or hashlib.sha256(path.read_bytes()).hexdigest() != expected:
            raise RuntimeError('Missing or modified original model: ' + name)
        if args.converter:
            converter = args.converter.resolve(strict=True)
            environment = os.environ.copy()
            converter_lib = converter.parents[1] / 'lib'
            environment['LD_LIBRARY_PATH'] = str(converter_lib) + os.pathsep + environment.get('LD_LIBRARY_PATH', '')
            subprocess.run([str(converter), '--fmk=TFLITE', '--modelFile=' + str(path),
                            '--outputFile=' + str(path.with_suffix(''))], env=environment, check=True)
    recorded = json.loads((MODELS / 'manifest.json').read_text())
    for name, metadata in recorded['files'].items():
        path = MODELS / name
        if not path.exists():
            raise RuntimeError('Missing packaged model: ' + name)
        actual = hashlib.sha256(path.read_bytes()).hexdigest()
        if actual != metadata['sha256']:
            raise RuntimeError('Model checksum differs from tested package: ' + name)
        print('VERIFIED', name, path.stat().st_size, actual)


if __name__ == '__main__':
    main()
