/** Proposed wire types only. Group 2 implements the N-API bridge; no native functions here. */
export type P0Gesture = 'HEAD_LEFT' | 'HEAD_RIGHT' | 'MOUTH_OPEN' | 'EYES_CLOSED';
export interface GestureEvent {
  schemaVersion: number;
  gesture: P0Gesture;
  confidence: number;
  durationMs: number;
  timestampMs: number;
}
export interface GestureConfig {
  gesture: P0Gesture;
  enabled: boolean;
  baseline: number;
  activationThreshold: number;
  releaseThreshold: number;
  holdMs: number;
  cooldownMs: number;
  polarity: number; // exactly 1 or -1; required when serialized by this implementation
  minQuality: number;
}
export interface CalibrationProfile {
  schemaVersion: number;
  profileId: string;
  gestures: GestureConfig[]; // exactly one entry for each of the four P0 names
}
export interface FrameInput {
  buffer: ArrayBuffer;
  width: number;
  height: number;
  rowStrideBytes: number;
  format: 'RGB888' | 'RGBA8888' | 'BGRA8888';
  rotationClockwise: number; // 0/90/180/270
  bufferMirrored: boolean;
  timestampMs: number; // monotonic, strictly increasing, integer, <= Number.MAX_SAFE_INTEGER
}
