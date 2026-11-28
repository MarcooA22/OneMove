# Independent vision implementation for comparison

Start with vision-a/README.md, vision-a/docs/COMPARISON.md and vision-a/docs/integration-contract.md. This independent C++17 alternative preserves the existing app, bridge and model pipeline. It uses legacy 192x192 / 468-point landmarks, rather than the main plan’s 256x256 / 478-point model. Do not interchange weights and decoders.

Validation: 24 synthetic cases and static native Linux inference. HarmonyOS, camera and real-user checks remain pending. Model weights and fixture pixels are not committed; use the pinned download/conversion scripts.
