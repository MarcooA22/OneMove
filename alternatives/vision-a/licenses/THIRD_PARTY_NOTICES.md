# Third-party provenance

## MediaPipe project and model assets

Copyright Google LLC / respective MediaPipe authors. The upstream MediaPipe project is distributed under Apache License 2.0; an unmodified copy of its license and preserved notices is included in `MediaPipe-APACHE-2.0.txt`. No MediaPipe framework library is bundled or linked by this module.

Downloaded originals:

- https://storage.googleapis.com/mediapipe-assets/face_detection_short_range.tflite
- https://storage.googleapis.com/mediapipe-assets/face_landmark.tflite

Exact byte counts, hashes and converted artifacts are in the model manifest. The `.ms` files are conversions of those weights by MindSpore Lite 2.1.0, not new training or independently authored models.

BlazeFace's [official short-range model card](https://storage.googleapis.com/mediapipe-assets/MediaPipe%20BlazeFace%20Model%20Card%20%28Short%20Range%29.pdf) explicitly states Apache 2.0. The face-landmark asset is the legacy 192x192 / 468-point model referenced by [the upstream graph](https://github.com/google-ai-edge/mediapipe/blob/master/mediapipe/modules/face_landmark/face_landmark_cpu.pbtxt). A separate model-card/license record tied to that exact weight hash was not verified. The newer Face Mesh V2 card describes a different 256x256 input; it is not used to claim specifications for this model. Preserve provenance and resolve that exact-asset licensing point before public redistribution of the final team repository.

## MindSpore Lite

Copyright Huawei Technologies Co., Ltd and MindSpore contributors. MindSpore is distributed under Apache 2.0. The downloaded development distribution is version 2.1.0, official release hash `b267e5726720329200389e47a178c4f882bf526833b714ba6e630c8e2920fe89`. Its runtime, converter and glog binaries are not redistributed in this archive. `tools/setup_host.py` obtains the official distribution for local development. The final app uses the runtime provided by its own HarmonyOS/OpenHarmony SDK; follow that SDK's redistribution terms.

The Apache license text included for MediaPipe also contains the standard Apache terms. This notice does not assert that third-party dependencies or a user's proprietary app inherit the same license automatically.

## New module and development fixture

No overall license was selected for the team's new source code in this session. The team can add its chosen license after reviewing the AI-generated contribution and the upstream assets.

The public MediaPipe portrait fixture was used only for local development; its pixels are not included. `tools/host_fixture.py` downloads that exact publicly hosted sample on explicit execution and verifies its checksum. Synthetic tests contain no photographs or personal information.
