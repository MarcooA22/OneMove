#ifndef MOTIONACCESS_VISION_MS_SELFTEST_H
#define MOTIONACCESS_VISION_MS_SELFTEST_H

#include <string>

#include "rawfile/raw_file_manager.h"

namespace motionaccess {

// Carga `rawfilePath` (p. ej. "models/face_detector.ms") desde rawfile, lo construye con
// MindSpore Lite, lo ejecuta con una entrada sintetica y devuelve un informe de texto
// (tensores, tiempos, estadisticas de salida). Es una prueba de entorno, no el motor final.
std::string RunModelSelfTest(NativeResourceManager *mgr, const std::string &rawfilePath);

}  // namespace motionaccess

#endif  // MOTIONACCESS_VISION_MS_SELFTEST_H
