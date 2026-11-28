#pragma once

#include "capture/CaptureSource.h"

#include <QVector>

#include <memory>

namespace djv {

/// Lists loopback/render devices available for capture.
QVector<CaptureDeviceInfo> listCaptureDevices(QString* error = nullptr);

/// Creates a capture source for `deviceId`. An empty id selects the default
/// output device. Returns nullptr and fills `error` when the device cannot be
/// used on this platform.
std::unique_ptr<CaptureSource> createCaptureSource(const QString& deviceId,
                                                   QString* error = nullptr);

/// True when the build runs on top of the real Windows WASAPI backend.
bool captureBackendIsNative();

QString captureBackendName();

} // namespace djv
