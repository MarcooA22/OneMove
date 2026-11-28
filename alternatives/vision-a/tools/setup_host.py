#!/usr/bin/env python3
"""Fetch the exact official Linux x86_64 development runtime; never part of the app."""
import hashlib
import io
from pathlib import Path
import platform
import tarfile
import urllib.request

URL = 'https://ms-release.obs.cn-north-4.myhuaweicloud.com/2.1.0/MindSpore/lite/release/linux/x86_64/mindspore-lite-2.1.0-linux-x64.tar.gz'
SHA256 = 'b267e5726720329200389e47a178c4f882bf526833b714ba6e630c8e2920fe89'
root = Path(__file__).resolve().parents[1] / '.deps'
if platform.system() != 'Linux' or platform.machine() not in ('x86_64', 'AMD64'):
    raise SystemExit('This helper is for Linux x86_64 development only. Use your native HarmonyOS SDK for the app.')
with urllib.request.urlopen(URL, timeout=120) as response:
    archive = response.read()
if hashlib.sha256(archive).hexdigest() != SHA256:
    raise SystemExit('Runtime checksum mismatch')
root.mkdir(exist_ok=True)
with tarfile.open(fileobj=io.BytesIO(archive), mode='r:gz') as tar:
    # Python >=3.12; safe extraction blocks unexpected absolute/escaping paths.
    tar.extractall(root, filter='data')
print(root / 'mindspore-lite-2.1.0-linux-x64')
