#!/usr/bin/env python3
"""Optional public development image. Explicit download; never camera capture or app runtime."""
import hashlib
from pathlib import Path
import urllib.request
from PIL import Image
import io

url = 'https://storage.googleapis.com/mediapipe-assets/portrait.jpg'
expected = 'a6f11efaa834706db23f275b6115058fa87fc7f14362681e6abe14e82749de3e'
with urllib.request.urlopen(url, timeout=60) as response:
    data = response.read()
if hashlib.sha256(data).hexdigest() != expected:
    raise SystemExit('Fixture checksum changed; review the source before using it')
output = Path(__file__).resolve().parents[1] / 'build' / 'portrait.ppm'
output.parent.mkdir(exist_ok=True)
Image.open(io.BytesIO(data)).convert('RGB').save(output)
print(output)
